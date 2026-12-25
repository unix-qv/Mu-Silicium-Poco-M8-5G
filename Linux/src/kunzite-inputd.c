/*
 * kunzite-inputd.c — Native Alpine/postmarketOS userspace uinput bridge for POCO M8 5G (kunzite)
 *
 * Bridges the verified hardware MMIO paths extracted from kunzite bringup:
 *   1. FocalTech FT5672 touchscreen (ID 0x5672) over bit-banged TLMM SPI (0x0f10a000, GPIO 10..13)
 *      -> /dev/uinput multi-touch MT-B device (1080x2392, 10 slots, BTN_TOUCH)
 *   2. Qualcomm SPMI PMIC Arbiter PON Power & Vol- (0x0c400000 / 0x0c440000, PPID 0x01300)
 *      + PM6450 GPIO1 Vol+ (PPID 0x18800, active-low)
 *      -> /dev/uinput keyboard device (KEY_POWER, KEY_VOLUMEUP, KEY_VOLUMEDOWN)
 *   3. --route mode: verifies USB dwc3 hardware readiness before insmod dwc3.ko
 *
 * Compiles statically against musl libc (zero runtime dependencies, pure Alpine Linux).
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

static volatile sig_atomic_t g_stop = 0;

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

/* ---------- 1. USB dwc3 route/readiness check (--route) ---------- */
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
        perror("kunzite-inputd: open /dev/uinput (touch)");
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
    usetup.id.vendor = 0x2808;
    usetup.id.product = 0x5672;
    usetup.id.version = 1;
    snprintf(usetup.name, UINPUT_MAX_NAME_SIZE, "kunzite-fts-touchscreen");

    if (ioctl(fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("kunzite-inputd: UI_DEV_CREATE (touch)");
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

/* ---------- 3. FocalTech FT5672 bit-banged SPI over TLMM (0x0f10a000) ---------- */
static volatile uint32_t *g_tlmm = NULL;

static uint16_t fts_crc16(const uint8_t *buf, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++) {
            if (crc & 1) crc = (uint16_t)((crc >> 1) ^ 0x8408);
            else crc >>= 1;
        }
    }
    return crc;
}

static int read_fts(uint8_t reg, uint8_t *out, int len) {
    if (!g_tlmm) return 0;
    if (len == 1) {
        if (reg != 0x9F && reg != 0xA3) return 0;
    } else if (!(reg == 0x01 && len == 0x54)) {
        return 0;
    }

    uint8_t rx[128];
    int total = len + 9;
    volatile uint8_t *base = (volatile uint8_t *)g_tlmm;

    for (int attempt = 0; attempt < 3; attempt++) {
        /* CS low */
        *(volatile uint32_t *)(base + 0x3004) = 0;
        spin_delay(40);

        for (int i = 0; i < total; i++) {
            uint8_t tx = 0;
            if (i == 0) tx = reg;
            else if (i == 1) tx = 0xA0;
            else if (i == 3) tx = (uint8_t)len;

            uint8_t val = 0;
            for (int bit = 7; bit >= 0; bit--) {
                uint32_t mosi = ((tx >> bit) & 1U) << 1;
                *(volatile uint32_t *)(base + 0x1004) = mosi;
                spin_delay(25);
                *(volatile uint32_t *)(base + 0x2004) = 2; /* SCLK high */
                spin_delay(25);
                uint32_t miso = *(volatile uint32_t *)(base + 0x0004) & 1U;
                *(volatile uint32_t *)(base + 0x2004) = 0; /* SCLK low */
                spin_delay(25);
                val = (uint8_t)((val << 1) | miso);
            }
            rx[i] = val;
        }

        spin_delay(40);
        *(volatile uint32_t *)(base + 0x3004) = 2; /* CS high */
        dsb_sy();
        usleep(150);

        /* Status byte check (rx[3]) */
        if (rx[3] & 0xA0) continue;

        uint16_t calc = fts_crc16(rx + 7, (size_t)len);
        uint16_t got = (uint16_t)rx[7 + len] | ((uint16_t)rx[8 + len] << 8);
        if (calc == got) {
            memcpy(out, rx + 7, (size_t)len);
            return 1;
        }
    }
    return 0;
}

/* ---------- 4. SPMI PMIC PON Power Button thread ---------- */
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
    if (arb == MAP_FAILED) {
        close(mem_fd);
        return NULL;
    }

    uint32_t ver = arb[0] >> 28;
    if (ver != 7) {
        munmap((void *)arb, 0x10000);
        close(mem_fd);
        return NULL;
    }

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
    if (pon_ch < 0) {
        close(mem_fd);
        return NULL;
    }

    /* Map entire SPMI Observer region (1024 * 32B = 32 KiB) so both PON and GPIO1 are accessible */
    volatile uint8_t *obs = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, 0x0c440000UL);
    close(mem_fd);
    if (obs == MAP_FAILED) return NULL;

    volatile uint32_t *ch_pon = (volatile uint32_t *)(obs + ((uint32_t)pon_ch << 5));
    const uint32_t base_cmd = 0x08000040U; /* reg 0x04 */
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
        if (spmi_read8(cand, base_cmd, &gtype) == 0 && gtype == 0x10) {
            ch_vup = cand;
        }
    }

    int ufd = create_power_uinput();
    if (ufd < 0) {
        munmap((void *)obs, 0x10000);
        return NULL;
    }
    fprintf(stderr, "kunzite-inputd: buttons ready (PON ch=%d, VolUp ch=%d)\n",
            pon_ch, ch_vup ? volup_ch : -1);

    int last_raw[3] = {-1, -1, -1};
    int stable[3]   = {0, 0, 0};
    int cnt[3]      = {0, 0, 0};
    const uint16_t kcodes[3] = {KEY_POWER, KEY_VOLUMEDOWN, KEY_VOLUMEUP};

    while (!g_stop) {
        uint8_t rt = 0;
        if (spmi_read8(ch_pon, base_cmd + 0xC0, &rt) != 0) break;
        int cur[3];
        cur[0] = (rt >> 7) & 1; /* KPDPWR_N */
        cur[1] = (rt >> 6) & 1; /* RESIN_N (Vol-) */
        cur[2] = 0;
        if (ch_vup) {
            uint8_t st1 = 1;
            if (spmi_read8(ch_vup, base_cmd + 0x40, &st1) == 0) {
                cur[2] = !(st1 & 1); /* PM6450 GPIO1 active-low (Vol+) */
            }
        }

        int emit_sync = 0;
        for (int k = 0; k < 3; k++) {
            if (cur[k] == last_raw[k]) {
                cnt[k]++;
            } else {
                last_raw[k] = cur[k];
                cnt[k] = 1;
            }
            if (cnt[k] >= 2 && cur[k] != stable[k]) {
                stable[k] = cur[k];
                emit_ev(ufd, EV_KEY, kcodes[k], stable[k]);
                emit_sync = 1;
            }
        }
        if (emit_sync) {
            emit_ev(ufd, EV_SYN, SYN_REPORT, 0);
        }
        usleep(20000);
    }

    ioctl(ufd, UI_DEV_DESTROY);
    close(ufd);
    munmap((void *)obs, 0x10000);
    return NULL;
}

/* ---------- 5. Main touch loop ---------- */
int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--route") == 0) {
        return check_usb_route();
    }

    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);

    /* Only run on real kunzite device tree (graceful no-op in QEMU) */
    char model[128] = {0};
    int mfd = open("/proc/device-tree/model", O_RDONLY);
    if (mfd >= 0) {
        ssize_t n = read(mfd, model, sizeof(model) - 1);
        close(mfd);
        if (n > 0) model[n] = '\0';
    }
    if (strstr(model, "kunzite") == NULL && !(argc >= 2 && strcmp(argv[1], "--force") == 0)) {
        fprintf(stderr, "kunzite-inputd: non-kunzite model ('%s'), exiting cleanly\n", model);
        return 0;
    }

    pthread_t pth;
    int pth_ok = (pthread_create(&pth, NULL, power_thread, NULL) == 0);

    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (mem_fd < 0) {
        perror("kunzite-inputd: /dev/mem");
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }

    g_tlmm = mmap(NULL, 0x4000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, 0x0f10a000UL);
    close(mem_fd);
    if (g_tlmm == MAP_FAILED) {
        g_tlmm = NULL;
        perror("kunzite-inputd: mmap TLMM");
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }

    /* Verify TLMM GPIO 10..13 config set by UEFI loader */
    uint32_t g0 = g_tlmm[0x0000 / 4] & 0x3FF;
    uint32_t g1 = g_tlmm[0x1000 / 4] & 0x3FF;
    uint32_t g2 = g_tlmm[0x2000 / 4] & 0x3FF;
    uint32_t g3 = g_tlmm[0x3000 / 4] & 0x3FF;
    if (g0 != 0x003 || g1 != 0x280 || g2 != 0x280 || g3 != 0x280) {
        fprintf(stderr, "kunzite-inputd: unexpected TLMM cfg (%03x %03x %03x %03x)\n", g0, g1, g2, g3);
    }

    /* Probe FocalTech FT5672 (0x56 / 0x72) */
    int fts_ok = 0;
    for (int i = 0; i < 10; i++) {
        uint8_t id_h = 0, id_l = 0;
        if (read_fts(0xA3, &id_h, 1) && read_fts(0x9F, &id_l, 1) && id_h == 0x56 && id_l == 0x72) {
            fts_ok = 1;
            break;
        }
        usleep(30000);
    }

    if (!fts_ok) {
        fprintf(stderr, "kunzite-inputd: FocalTech FT5672 not detected, keeping power thread alive\n");
        if (pth_ok) pthread_join(pth, NULL);
        return 0;
    }

    int tfd = create_touch_uinput();
    if (tfd < 0) {
        if (pth_ok) pthread_join(pth, NULL);
        return 1;
    }
    fprintf(stderr, "kunzite-inputd: FocalTech FT5672 (1080x2392) uinput touchscreen active\n");

    int active_id[MAX_SLOTS];
    for (int i = 0; i < MAX_SLOTS; i++) active_id[i] = -1;
    int next_tid = 1;
    int any_down = 0;
    uint8_t buf[0x54];

    while (!g_stop) {
        if (!read_fts(0x01, buf, 0x54)) {
            usleep(6000);
            continue;
        }

        int seen[MAX_SLOTS] = {0};
        int sx[MAX_SLOTS] = {0};
        int sy[MAX_SLOTS] = {0};
        int changed = 0;

        if (!(buf[1] == 0xFF && buf[2] == 0xFF && buf[3] == 0xFF)) {
            int n = buf[1] & 0x0F;
            if (n > MAX_SLOTS) n = MAX_SLOTS;
            for (int i = 0; i < n; i++) {
                const uint8_t *p = buf + 4 + i * 8;
                uint8_t ev = p[0] >> 6;
                uint8_t id = p[2] >> 4;
                if (id >= MAX_SLOTS) continue;
                if (ev == 1 || ev == 3) continue; /* UP or NONE */
                int x = ((p[0] & 0x0F) << 8) | p[1];
                int y = ((p[2] & 0x0F) << 8) | p[3];
                if (x >= TOUCH_MAX_X || y >= TOUCH_MAX_Y) continue;
                seen[id] = 1;
                sx[id] = x;
                sy[id] = y;
            }
        }

        int down_count = 0;
        int first_x = -1, first_y = -1;

        for (int id = 0; id < MAX_SLOTS; id++) {
            if (seen[id]) {
                down_count++;
                if (first_x < 0) {
                    first_x = sx[id];
                    first_y = sy[id];
                }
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

        if (changed) {
            emit_ev(tfd, EV_SYN, SYN_REPORT, 0);
            usleep(4000); /* 250 Hz while touching */
        } else {
            usleep(10000); /* 100 Hz idle */
        }
    }

    ioctl(tfd, UI_DEV_DESTROY);
    close(tfd);
    munmap((void *)g_tlmm, 0x4000);
    if (pth_ok) pthread_join(pth, NULL);
    return 0;
}
