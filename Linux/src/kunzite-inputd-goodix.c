/*
 * kunzite-inputd-goodix.c — Native Alpine/postmarketOS userspace uinput bridge
 * for Xiaomi POCO M8 5G (kunzite) with Goodix GT9916K (goodix,brl-d / Berlin-D SPI)
 *
 * Bridges:
 *   1. Goodix GT9916K (Berlin-D) touchscreen over bit-banged TLMM SPI (0x0f10a000, GPIO 10..13)
 *      Protocol matches mainline Linux drivers/input/touchscreen/goodix_berlin_spi.c + core.c:
 *        - SPI Mode 0: Read  = 0xF1 + BE32(addr) + 3x 0xFF dummy + payload
 *                      Write = 0xF0 + BE32(addr) + payload
 *        - Berlin-D FW version addr = 0x10014, IC info addr = 0x10070
 *        - Dynamically extracts touch_data_addr from IC_INFO struct
 *        - Auto-handles both 1x (1080x2392) and Xiaomi 16x subpixel (0x4380x0x9580) coords
 *        -> /dev/uinput multi-touch MT-B device (1080x2392, 10 slots, BTN_TOUCH)
 *   2. Qualcomm SPMI PMIC Arbiter PON Power & Vol- (0x0c400000 / 0x0c440000, PPID 0x01300)
 *      + PM6450 GPIO1 Vol+ (PPID 0x18800, active-low)
 *      -> /dev/uinput keyboard device (KEY_POWER, KEY_VOLUMEUP, KEY_VOLUMEDOWN)
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define TOUCH_MAX_X 1080
#define TOUCH_MAX_Y 2392
#define MAX_SLOTS   10

#define GOODIX_SPI_WRITE_FLAG       0xF0
#define GOODIX_SPI_READ_FLAG        0xF1
#define GOODIX_BRL_D_DUMMY_LEN      3
#define GOODIX_BRL_D_READ_PREFIX    (1 + 4 + GOODIX_BRL_D_DUMMY_LEN)
#define GOODIX_BRL_WRITE_PREFIX     (1 + 4)

#define GOODIX_BOOTOPTION_ADDR      0x10000U
#define GOODIX_BRL_D_FW_VER_ADDR    0x10014U
#define GOODIX_BRL_D_IC_INFO_ADDR   0x10070U
#define GOODIX_BRL_D_FALLBACK_TDATA 0x10308U

#define GOODIX_TOUCH_EVENT          0x80
#define GOODIX_REQUEST_EVENT        0x40
#define GOODIX_HEADER_SIZE          8
#define GOODIX_TOUCH_SIZE           8
#define GOODIX_CHECKSUM_SIZE        2

static volatile sig_atomic_t g_stop = 0;
static volatile uint32_t *g_tlmm = NULL;

static void on_sig(int sig) {
    (void)sig;
    g_stop = 1;
}

static inline void dsb_sy(void) {
#if defined(__aarch64__)
    __asm__ volatile("dsb sy" ::: "memory");
#else
    __sync_synchronize();
#endif
}

static inline void spin_delay(int iters) {
    volatile int i = 0;
    while (i < iters) i++;
}

static inline uint16_t get_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline uint32_t get_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* ---------- 1. USB dwc3 route check (--route) ---------- */
static int check_usb_route(void) {
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    if (fd < 0) return 11;

    volatile uint32_t *m1 = mmap(NULL, 0x2000, PROT_READ, MAP_SHARED, fd, 0x15000000UL);
    volatile uint32_t *m2 = mmap(NULL, 0x1000, PROT_READ, MAP_SHARED, fd, 0x15084000UL);
    volatile uint32_t *m3 = mmap(NULL, 0x1000, PROT_READ, MAP_SHARED, fd, 0x0a60c000UL);
    close(fd);

    if (m1 == MAP_FAILED || m2 == MAP_FAILED || m3 == MAP_FAILED) return 11;

    int rc = 0;
    if ((m1[0] & 9U) != 0) rc = 12;
    else if (m1[0x24 / 4] != 0x6000004DU) rc = 12;
    else if (m1[0x810 / 4] != 0x80000080U) rc = 13;
    else if (m1[0xc10 / 4] != 4U) rc = 13;
    else if ((m1[0x1010 / 4] & 0x30000U) != 0x10000U) rc = 14;
    else if ((m2[0] & 1U) != 0) rc = 14;
    else if (m3[0x120 / 4] != 0x5533330AU) rc = 15;

    munmap((void *)m1, 0x2000);
    munmap((void *)m2, 0x1000);
    munmap((void *)m3, 0x1000);
    return rc;
}

/* ---------- 2. uinput helpers ---------- */
static int emit_ev(int fd, uint16_t type, uint16_t code, int32_t value) {
    struct input_event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    ev.code = code;
    ev.value = value;
    return write(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev) ? 0 : -1;
}

static int setup_abs(int fd, int code, int min_v, int max_v) {
    struct uinput_abs_setup abs_setup;
    memset(&abs_setup, 0, sizeof(abs_setup));
    abs_setup.code = code;
    abs_setup.absinfo.minimum = min_v;
    abs_setup.absinfo.maximum = max_v;
    abs_setup.absinfo.resolution = 15;
    return ioctl(fd, UI_ABS_SETUP, &abs_setup);
}

static int create_touch_uinput(void) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) fd = open("/dev/input/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("kunzite-inputd-goodix: open /dev/uinput (touch)");
        return -1;
    }

    ioctl(fd, UI_SET_EVBIT, EV_SYN);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ioctl(fd, UI_SET_EVBIT, EV_ABS);
    ioctl(fd, UI_SET_KEYBIT, BTN_TOUCH);
    ioctl(fd, UI_SET_PROPBIT, INPUT_PROP_DIRECT);

    ioctl(fd, UI_SET_ABSBIT, ABS_X);
    ioctl(fd, UI_SET_ABSBIT, ABS_Y);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_SLOT);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_TRACKING_ID);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_POSITION_X);
    ioctl(fd, UI_SET_ABSBIT, ABS_MT_POSITION_Y);

    setup_abs(fd, ABS_X, 0, TOUCH_MAX_X - 1);
    setup_abs(fd, ABS_Y, 0, TOUCH_MAX_Y - 1);
    setup_abs(fd, ABS_MT_SLOT, 0, MAX_SLOTS - 1);
    setup_abs(fd, ABS_MT_TRACKING_ID, 0, 65535);
    setup_abs(fd, ABS_MT_POSITION_X, 0, TOUCH_MAX_X - 1);
    setup_abs(fd, ABS_MT_POSITION_Y, 0, TOUCH_MAX_Y - 1);

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_SPI;
    usetup.id.vendor = 0x27c6;
    usetup.id.product = 0x9916;
    usetup.id.version = 1;
    snprintf(usetup.name, UINPUT_MAX_NAME_SIZE, "kunzite-goodix-touchscreen");

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("kunzite-inputd-goodix: UI_DEV_CREATE (touch)");
        close(fd);
        return -1;
    }
    return fd;
}

static int create_power_uinput(void) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) fd = open("/dev/input/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return -1;

    ioctl(fd, UI_SET_EVBIT, EV_SYN);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    ioctl(fd, UI_SET_KEYBIT, KEY_POWER);
    ioctl(fd, UI_SET_KEYBIT, KEY_VOLUMEUP);
    ioctl(fd, UI_SET_KEYBIT, KEY_VOLUMEDOWN);

    struct uinput_setup usetup;
    memset(&usetup, 0, sizeof(usetup));
    usetup.id.bustype = BUS_HOST;
    usetup.id.vendor = 0x17cb;
    usetup.id.product = 0x1300;
    usetup.id.version = 2;
    snprintf(usetup.name, UINPUT_MAX_NAME_SIZE, "kunzite-pmic-buttons");

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* ---------- 3. Goodix Berlin-D (GT9916K) bit-banged SPI over TLMM (0x0f10a000) ---------- */
static void spi_xfer_bytes(const uint8_t *tx, uint8_t *rx, size_t len) {
    volatile uint8_t *base = (volatile uint8_t *)g_tlmm;
    *(volatile uint32_t *)(base + 0x3004) = 0; /* CS low */
    spin_delay(40);

    for (size_t i = 0; i < len; i++) {
        uint8_t out_b = tx ? tx[i] : 0x00;
        uint8_t in_b = 0;
        for (int bit = 7; bit >= 0; bit--) {
            uint32_t mosi = ((out_b >> bit) & 1U) << 1;
            *(volatile uint32_t *)(base + 0x1004) = mosi;
            spin_delay(20);
            *(volatile uint32_t *)(base + 0x2004) = 2; /* SCLK high */
            spin_delay(20);
            uint32_t miso = *(volatile uint32_t *)(base + 0x0004) & 1U;
            *(volatile uint32_t *)(base + 0x2004) = 0; /* SCLK low */
            spin_delay(20);
            in_b = (uint8_t)((in_b << 1) | miso);
        }
        if (rx) rx[i] = in_b;
    }

    spin_delay(40);
    *(volatile uint32_t *)(base + 0x3004) = 2; /* CS high */
    dsb_sy();
    usleep(80);
}

static int goodix_spi_read(uint32_t addr, uint8_t *out, size_t len) {
    if (!g_tlmm || len > 1024) return 0;
    uint8_t tx[GOODIX_BRL_D_READ_PREFIX + 1024];
    uint8_t rx[GOODIX_BRL_D_READ_PREFIX + 1024];
    memset(tx, 0, GOODIX_BRL_D_READ_PREFIX + len);
    tx[0] = GOODIX_SPI_READ_FLAG;
    tx[1] = (uint8_t)((addr >> 24) & 0xFF);
    tx[2] = (uint8_t)((addr >> 16) & 0xFF);
    tx[3] = (uint8_t)((addr >> 8) & 0xFF);
    tx[4] = (uint8_t)(addr & 0xFF);
    tx[5] = 0xFF;
    tx[6] = 0xFF;
    tx[7] = 0xFF;
    spi_xfer_bytes(tx, rx, GOODIX_BRL_D_READ_PREFIX + len);
    memcpy(out, rx + GOODIX_BRL_D_READ_PREFIX, len);
    return 1;
}

static int goodix_spi_write(uint32_t addr, const uint8_t *in, size_t len) {
    if (!g_tlmm || len > 256) return 0;
    uint8_t tx[GOODIX_BRL_WRITE_PREFIX + 256];
    tx[0] = GOODIX_SPI_WRITE_FLAG;
    tx[1] = (uint8_t)((addr >> 24) & 0xFF);
    tx[2] = (uint8_t)((addr >> 16) & 0xFF);
    tx[3] = (uint8_t)((addr >> 8) & 0xFF);
    tx[4] = (uint8_t)(addr & 0xFF);
    memcpy(tx + GOODIX_BRL_WRITE_PREFIX, in, len);
    spi_xfer_bytes(tx, NULL, GOODIX_BRL_WRITE_PREFIX + len);
    return 1;
}

static int goodix_checksum_valid(const uint8_t *data, size_t size) {
    if (size < GOODIX_CHECKSUM_SIZE) return 0;
    uint32_t sum = 0;
    for (size_t i = 0; i < size - GOODIX_CHECKSUM_SIZE; i++)
        sum += data[i];
    return (uint16_t)sum == get_le16(data + size - GOODIX_CHECKSUM_SIZE);
}

static int goodix_is_dummy(const uint8_t *data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        if (data[i] != 0x00 && data[i] != 0xFF) return 0;
    }
    return 1;
}

static int goodix_parse_ic_info(const uint8_t *data, uint16_t length, uint32_t *touch_addr_out) {
    /* Matches mainline goodix_berlin_parse_ic_info() byte-for-byte */
    size_t off = 0;
    off += 2;  /* length */
    off += 16; /* goodix_berlin_ic_info_version */
    off += 10; /* goodix_berlin_ic_info_feature */
    off += 4;  /* drv_num, sen_num, button_num, force_num */
    if (off >= length) return 0;

    for (int k = 0; k < 5; k++) {
        uint8_t n = data[off++];
        off += (size_t)n * 2;
        if (off >= length) return 0;
    }
    /* Inside goodix_berlin_ic_info_misc (packed):
     *   +0..+43: cmd/reply/fw_state/fw_buf/frame_data/pack/lens (44 bytes)
     *   +44: touch_data_addr (u32)
     *   +48: touch_data_head_len (u16, typically 8)
     *   +50: point_struct_len (u16, typically 8)
     */
    if (off + 52 > length) return 0;
    uint32_t taddr = get_le32(data + off + 44);
    if (taddr < 0x10000U || taddr > 0x40000U) return 0;
    *touch_addr_out = taddr;
    return 1;
}

static int goodix_probe(uint32_t *touch_addr_out) {
    uint8_t raw_len[2] = {0};
    uint8_t afe[1024];

    for (int attempt = 0; attempt < 10; attempt++) {
        /* 1. Try reading IC_INFO directly (controller already running after UEFI/ABL) */
        if (goodix_spi_read(GOODIX_BRL_D_IC_INFO_ADDR, raw_len, 2)) {
            uint16_t len = get_le16(raw_len);
            if (len >= 64 && len < sizeof(afe)) {
                if (goodix_spi_read(GOODIX_BRL_D_IC_INFO_ADDR, afe, len) &&
                    !goodix_is_dummy(afe, len) &&
                    goodix_checksum_valid(afe, len) &&
                    goodix_parse_ic_info(afe, len, touch_addr_out)) {
                    return 1;
                }
            }
        }
        /* 2. Fallback: verify FW version checksum at 0x10014 */
        uint8_t fwv[28];
        if (goodix_spi_read(GOODIX_BRL_D_FW_VER_ADDR, fwv, sizeof(fwv)) &&
            !goodix_is_dummy(fwv, sizeof(fwv)) &&
            goodix_checksum_valid(fwv, sizeof(fwv))) {
            *touch_addr_out = GOODIX_BRL_D_FALLBACK_TDATA;
            return 1;
        }
        usleep(30000);
    }
    return 0;
}

/* ---------- 4. SPMI PMIC Buttons thread (Power, Vol-, Vol+) ---------- */
static int spmi_read8(volatile uint32_t *ch, uint32_t cmd, uint8_t *val) {
    ch[0] = cmd;
    dsb_sy();
    for (int i = 0; i < 100; i++) {
        uint32_t st = ch[2] & 0xF;
        if (st != 0) {
            if (st != 1) return -1;
            *val = (uint8_t)(ch[6] & 0xFF);
            return 0;
        }
        usleep(15);
    }
    return -1;
}

static void *power_thread(void *arg) {
    (void)arg;
    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (mem_fd < 0) return NULL;

    volatile uint32_t *arb = mmap(NULL, 0x10000, PROT_READ, MAP_SHARED, mem_fd, 0x0c400000UL);
    if (arb == MAP_FAILED) { close(mem_fd); return NULL; }

    uint32_t ver = arb[0] >> 28;
    if (ver != 7) { munmap((void *)arb, 0x10000); close(mem_fd); return NULL; }

    uint32_t nch = arb[1] & 0x7FF;
    if (nch > 1024) nch = 1024;

    int pon_ch = -1, volup_ch = -1;
    volatile uint32_t *tbl = arb + (0x2000 / 4);
    for (uint32_t i = 0; i < nch; i++) {
        uint32_t ppid = tbl[i] & 0xFFF00U;
        if (ppid == 0x01300U && pon_ch < 0) pon_ch = (int)i;
        if (ppid == 0x18800U && volup_ch < 0) volup_ch = (int)i;
    }
    munmap((void *)arb, 0x10000);
    if (pon_ch < 0) { close(mem_fd); return NULL; }

    volatile uint8_t *obs = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, 0x0c440000UL);
    close(mem_fd);
    if (obs == MAP_FAILED) return NULL;

    volatile uint32_t *ch_pon = (volatile uint32_t *)(obs + ((uint32_t)pon_ch << 5));
    const uint32_t base_cmd = 0x08000040U;
    uint8_t ptype = 0, psub = 0;
    if (spmi_read8(ch_pon, base_cmd, &ptype) != 0 || ptype != 0x01 ||
        spmi_read8(ch_pon, base_cmd + 0x10, &psub) != 0 || psub != 0x09) {
        munmap((void *)obs, 0x10000);
        return NULL;
    }

    volatile uint32_t *ch_vup = NULL;
    if (volup_ch >= 0) {
        volatile uint32_t *cand = (volatile uint32_t *)(obs + ((uint32_t)volup_ch << 5));
        uint8_t gtype = 0;
        if (spmi_read8(cand, base_cmd, &gtype) == 0 && gtype == 0x10)
            ch_vup = cand;
    }

    int ufd = create_power_uinput();
    if (ufd < 0) { munmap((void *)obs, 0x10000); return NULL; }
    fprintf(stderr, "kunzite-inputd-goodix: buttons ready (PON ch=%d, VolUp ch=%d)\n",
            pon_ch, ch_vup ? volup_ch : -1);

    int last_raw[3] = {-1, -1, -1}, stable[3] = {0, 0, 0}, cnt[3] = {0, 0, 0};
    const uint16_t kcodes[3] = {KEY_POWER, KEY_VOLUMEDOWN, KEY_VOLUMEUP};

    while (!g_stop) {
        uint8_t rt = 0;
        if (spmi_read8(ch_pon, base_cmd + 0xC0, &rt) != 0) break;
        int cur[3];
        cur[0] = (rt >> 7) & 1;
        cur[1] = (rt >> 6) & 1;
        cur[2] = 0;
        if (ch_vup) {
            uint8_t st1 = 1;
            if (spmi_read8(ch_vup, base_cmd + 0x40, &st1) == 0)
                cur[2] = !(st1 & 1);
        }

        int emit_sync = 0;
        for (int k = 0; k < 3; k++) {
            if (cur[k] == last_raw[k]) cnt[k]++;
            else { last_raw[k] = cur[k]; cnt[k] = 1; }
            if (cnt[k] >= 2 && cur[k] != stable[k]) {
                stable[k] = cur[k];
                emit_ev(ufd, EV_KEY, kcodes[k], stable[k]);
                emit_sync = 1;
            }
        }
        if (emit_sync) emit_ev(ufd, EV_SYN, SYN_REPORT, 0);
        usleep(20000);
    }

    ioctl(ufd, UI_DEV_DESTROY);
    close(ufd);
    munmap((void *)obs, 0x10000);
    return NULL;
}

/* ---------- 5. Main Goodix GT9916K loop ---------- */
int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--route") == 0) {
        return check_usb_route();
    }
    if (argc >= 2 && strcmp(argv[1], "--version") == 0) {
        printf("kunzite-inputd-goodix (Goodix GT9916K Berlin-D SPI + PMIC buttons)\n");
        return 0;
    }

    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);

    char model[128] = {0};
    int mfd = open("/proc/device-tree/model", O_RDONLY);
    if (mfd >= 0) {
        ssize_t n = read(mfd, model, sizeof(model) - 1);
        close(mfd);
        if (n > 0) model[n] = '\0';
    }
    if (strstr(model, "kunzite") == NULL && !(argc >= 2 && strcmp(argv[1], "--force") == 0)) {
        fprintf(stderr, "kunzite-inputd-goodix: non-kunzite model ('%s'), exiting cleanly\n", model);
        return 0;
    }

    pthread_t pth;
    int pth_ok = (pthread_create(&pth, NULL, power_thread, NULL) == 0);

    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (mem_fd < 0) {
        perror("kunzite-inputd-goodix: /dev/mem");
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }

    g_tlmm = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, 0x0f10a000UL);
    close(mem_fd);
    if (g_tlmm == MAP_FAILED) {
        g_tlmm = NULL;
        perror("kunzite-inputd-goodix: mmap TLMM");
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }

    uint32_t touch_addr = 0;
    if (!goodix_probe(&touch_addr)) {
        fprintf(stderr, "kunzite-inputd-goodix: Goodix GT9916K (Berlin-D) not detected, keeping buttons alive\n");
        if (pth_ok) pthread_join(pth, NULL);
        return 0;
    }

    int debug_mode = 0;
    for (int a = 1; a < argc; a++) {
        if (strcmp(argv[a], "--debug") == 0) debug_mode = 1;
    }

    int tfd = create_touch_uinput();
    if (tfd < 0) {
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }
    fprintf(stderr, "kunzite-inputd-goodix: Goodix GT9916K active (touch_data_addr=0x%05x, 1080x2392, debug=%d)\n",
            touch_addr, debug_mode);

    int active_id[MAX_SLOTS];
    for (int i = 0; i < MAX_SLOTS; i++) active_id[i] = -1;
    int next_tid = 1;
    int any_down = 0;
    int subpixel_16x = -1; /* auto-detect 16x subpixel (0x4380 x 0x9580) vs 1x */
    uint8_t evbuf[GOODIX_HEADER_SIZE + MAX_SLOTS * GOODIX_TOUCH_SIZE + GOODIX_CHECKSUM_SIZE];
    const uint8_t zero_byte = 0;
    int dbg_count = 0;

    while (!g_stop) {
        /* Read header (8B) + 2 touches (16B) + cksum (2B) = 26B */
        size_t init_len = GOODIX_HEADER_SIZE + 2 * GOODIX_TOUCH_SIZE + GOODIX_CHECKSUM_SIZE;
        if (!goodix_spi_read(touch_addr, evbuf, init_len)) {
            usleep(6000);
            continue;
        }

        uint8_t status = evbuf[0];
        if (status == 0) {
            usleep(any_down ? 4000 : 10000);
            continue;
        }

        if (debug_mode && dbg_count < 30) {
            fprintf(stderr, "DBG[%d] st=%02x n=%u hdr_ok=%d raw:", dbg_count, status,
                    (unsigned)(evbuf[2] & 0x0F), goodix_checksum_valid(evbuf, GOODIX_HEADER_SIZE));
            for (size_t k = 0; k < init_len; k++) fprintf(stderr, " %02x", evbuf[k]);
            fprintf(stderr, "\n");
            fflush(stderr);
            dbg_count++;
        }

        if (!goodix_checksum_valid(evbuf, GOODIX_HEADER_SIZE)) {
            goodix_spi_write(touch_addr, &zero_byte, 1);
            usleep(4000);
            continue;
        }

        if (status & GOODIX_TOUCH_EVENT) {
            int n = evbuf[2] & 0x0F;
            if (n > MAX_SLOTS) n = MAX_SLOTS;

            int ok = 1;
            if (n > 2) {
                size_t rem_off = 2 * GOODIX_TOUCH_SIZE + GOODIX_CHECKSUM_SIZE;
                size_t rem_len = (size_t)(n - 2) * GOODIX_TOUCH_SIZE;
                ok = goodix_spi_read(touch_addr + GOODIX_HEADER_SIZE + rem_off,
                                     evbuf + GOODIX_HEADER_SIZE + rem_off, rem_len);
            }

            if (ok && (n == 0 || goodix_checksum_valid(evbuf + GOODIX_HEADER_SIZE,
                                                       (size_t)n * GOODIX_TOUCH_SIZE + GOODIX_CHECKSUM_SIZE))) {
                int seen[MAX_SLOTS] = {0};
                int sx[MAX_SLOTS] = {0};
                int sy[MAX_SLOTS] = {0};

                for (int i = 0; i < n; i++) {
                    const uint8_t *t = evbuf + GOODIX_HEADER_SIZE + i * GOODIX_TOUCH_SIZE;
                    uint8_t ptype = t[0] & 0x0F;
                    if (ptype == 1 || ptype == 3) continue; /* skip stylus */
                    uint8_t id = (t[0] >> 4) & 0x0F;
                    if (id >= MAX_SLOTS) continue;
                    int x = (int)get_le16(t + 2);
                    int y = (int)get_le16(t + 4);
                    if (subpixel_16x < 0 && (x >= TOUCH_MAX_X || y >= TOUCH_MAX_Y)) {
                        subpixel_16x = 1;
                    }
                    if (subpixel_16x == 1) {
                        x >>= 4;
                        y >>= 4;
                    }
                    if (x < 0) x = 0;
                    if (x >= TOUCH_MAX_X) x = TOUCH_MAX_X - 1;
                    if (y < 0) y = 0;
                    if (y >= TOUCH_MAX_Y) y = TOUCH_MAX_Y - 1;
                    seen[id] = 1;
                    sx[id] = x;
                    sy[id] = y;
                }

                int down_count = 0, first_x = -1, first_y = -1, changed = 0;
                for (int id = 0; id < MAX_SLOTS; id++) {
                    if (seen[id]) {
                        down_count++;
                        if (first_x < 0) { first_x = sx[id]; first_y = sy[id]; }
                        emit_ev(tfd, EV_ABS, ABS_MT_SLOT, id);
                        if (active_id[id] < 0) {
                            active_id[id] = next_tid++;
                            if (next_tid > 60000) next_tid = 1;
                            emit_ev(tfd, EV_ABS, ABS_MT_TRACKING_ID, active_id[id]);
                        }
                        emit_ev(tfd, EV_ABS, ABS_MT_POSITION_X, sx[id]);
                        emit_ev(tfd, EV_ABS, ABS_MT_POSITION_Y, sy[id]);
                        changed = 1;
                    } else if (active_id[id] >= 0) {
                        active_id[id] = -1;
                        emit_ev(tfd, EV_ABS, ABS_MT_SLOT, id);
                        emit_ev(tfd, EV_ABS, ABS_MT_TRACKING_ID, -1);
                        changed = 1;
                    }
                }

                if (down_count > 0) {
                    if (!any_down) {
                        emit_ev(tfd, EV_KEY, BTN_TOUCH, 1);
                        any_down = 1;
                    }
                    emit_ev(tfd, EV_ABS, ABS_X, first_x);
                    emit_ev(tfd, EV_ABS, ABS_Y, first_y);
                } else if (any_down) {
                    emit_ev(tfd, EV_KEY, BTN_TOUCH, 0);
                    any_down = 0;
                    changed = 1;
                }

                if (changed) emit_ev(tfd, EV_SYN, SYN_REPORT, 0);
            }
        }

        /* Clear event status register so Goodix delivers next frame */
        goodix_spi_write(touch_addr, &zero_byte, 1);
        usleep(any_down ? 4000 : 8000);
    }

    ioctl(tfd, UI_DEV_DESTROY);
    close(tfd);
    munmap((void *)g_tlmm, 0x4000);
    if (pth_ok) pthread_join(pth, NULL);
    return 0;
}
