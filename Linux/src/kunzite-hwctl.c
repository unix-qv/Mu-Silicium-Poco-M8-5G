/*
 * kunzite-hwctl.c — Hardware Torch (PM6150L SPMI 0x5D300) & AMOLED Brightness (DSI0 DCS 0x51)
 * for Xiaomi POCO M8 5G (kunzite, SM6475) on mainline Linux.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define SPMI_CORE_BASE   0x0C400000UL
#define SPMI_CNFG_BASE   0x0C42D000UL
#define SPMI_OBSRVR_BASE 0x0C440000UL
#define SPMI_CHNLS_BASE  0x0C500000UL

#define DSI0_BASE        0x0AE94000UL
#define DSI_DMA_SCRATCH  0xB8A00000UL /* Safe unused tail inside 43 MiB Display Reserved (0xB8000000..0xBAB00000) */
#define TLMM_BASE        0x0F100000UL
#define FG_GPIO_SDA      32           /* qupv3_se5 I2C SDA -> mpc8011b @ 0x55 */
#define FG_GPIO_SCL      33           /* qupv3_se5 I2C SCL -> mpc8011b @ 0x55 */
#define FG_I2C_ADDR      0x55

static inline void dsb_sy(void) {
#if defined(__aarch64__)
    __asm__ volatile("dsb sy" ::: "memory");
#else
    __sync_synchronize();
#endif
}

static int spmi_find_ppid(int mem_fd, uint32_t target_ppid) {
    volatile uint32_t *arb = mmap(NULL, 0x10000, PROT_READ, MAP_SHARED, mem_fd, SPMI_CORE_BASE);
    if (arb == MAP_FAILED) return -1;
    uint32_t ver = arb[0] >> 28;
    uint32_t nch = arb[1] & 0x7FF;
    if (nch > 1024) nch = 1024;
    int found = -1;
    if (ver == 7) {
        volatile uint32_t *tbl = arb + (0x2000 / 4);
        for (uint32_t i = 0; i < nch; i++) {
            if ((tbl[i] & 0xFFF00U) == target_ppid) {
                found = (int)i;
                break;
            }
        }
    }
    munmap((void *)arb, 0x10000);
    return found;
}

static int spmi_obs_read8(int mem_fd, int ch, uint8_t reg, uint8_t *val) {
    volatile uint8_t *obs = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, SPMI_OBSRVR_BASE);
    if (obs == MAP_FAILED) return -1;
    volatile uint32_t *c = (volatile uint32_t *)(obs + ((uint32_t)ch << 5));
    c[0] = 0x08000000U | ((uint32_t)reg << 4);
    dsb_sy();
    int rc = -1;
    for (int i = 0; i < 200; i++) {
        uint32_t st = c[2] & 0xF;
        if (st != 0) {
            if (st == 1) {
                *val = (uint8_t)(c[6] & 0xFF);
                rc = 0;
            }
            break;
        }
        usleep(15);
    }
    munmap((void *)obs, 0x10000);
    return rc;
}

static int spmi_ch_write8(int mem_fd, int ch, uint8_t reg, uint8_t val) {
    uint64_t phys = SPMI_CHNLS_BASE + ((uint64_t)ch << 12);
    volatile uint32_t *c = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, phys);
    if (c == MAP_FAILED) return -1;
    c[4] = val; /* PMIC_ARB_WDATA0 (+0x10) */
    dsb_sy();
    c[0] = 0x00000000U | ((uint32_t)reg << 4); /* SPMI_CMD_EXT_WRITEL = 0x00, bc = 0 (1 byte) */
    dsb_sy();
    int rc = -1;
    for (int i = 0; i < 300; i++) {
        uint32_t st = c[2] & 0xF; /* PMIC_ARB_STATUS (+0x08) */
        if (st != 0) {
            rc = (st == 1) ? 0 : -(int)st;
            break;
        }
        usleep(15);
    }
    munmap((void *)c, 0x1000);
    return rc;
}

static int cmd_probe(void) {
    int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (fd < 0) { perror("/dev/mem"); return 1; }

    int ch_pon = spmi_find_ppid(fd, 0x01300U);
    int ch_vup = spmi_find_ppid(fd, 0x18800U);
    int ch_fl  = spmi_find_ppid(fd, 0x5D300U);

    printf("SPMI PON   (0x01300): ch=%d", ch_pon);
    if (ch_pon >= 0) {
        uint8_t rt = 0;
        if (spmi_obs_read8(fd, ch_pon, 0x10, &rt) == 0) printf(" INT_RT_STS=0x%02x", rt);
    }
    printf("\n");

    printf("SPMI VOL+  (0x18800): ch=%d", ch_vup);
    if (ch_vup >= 0) {
        uint8_t t = 0, st = 0;
        spmi_obs_read8(fd, ch_vup, 0x04, &t);
        spmi_obs_read8(fd, ch_vup, 0x08, &st);
        printf(" TYPE=0x%02x STATUS1=0x%02x", t, st);
    }
    printf("\n");

    printf("SPMI FLASH (0x5D300): ch=%d", ch_fl);
    if (ch_fl >= 0) {
        uint8_t rev = 0, t = 0, sub = 0, men = 0, cen3 = 0, cen4 = 0;
        spmi_obs_read8(fd, ch_fl, 0x00, &rev);
        spmi_obs_read8(fd, ch_fl, 0x04, &t);
        spmi_obs_read8(fd, ch_fl, 0x05, &sub);
        spmi_obs_read8(fd, ch_fl, 0x46, &men);
        spmi_obs_read8(fd, ch_fl, 0x4C, &cen3);
        spmi_obs_read8(fd, ch_fl, 0x4E, &cen4);
        printf(" REV=0x%02x TYPE=0x%02x SUBTYPE=0x%02x MOD_EN=0x%02x CH_EN(3/4)=0x%02x/0x%02x",
               rev, t, sub, men, cen3, cen4);
    }
    printf("\n");

    volatile uint32_t *dsi = mmap(NULL, 0x1000, PROT_READ, MAP_SHARED, fd, DSI0_BASE);
    if (dsi != MAP_FAILED) {
        /* Qualcomm DSI 6G v2.x uses DSI_6G_REG_SHIFT = +4 (0x00 is HW_VERSION) */
        printf("DSI0 (0x0AE94000): VER=0x%08x CTRL=0x%08x STATUS0=0x%08x VID_CFG0=0x%08x CMD_CFG0=0x%08x TRIG_CTRL=0x%08x\n",
               dsi[0x00 / 4], dsi[0x04 / 4], dsi[0x08 / 4], dsi[0x10 / 4], dsi[0x40 / 4], dsi[0x84 / 4]);
        munmap((void *)dsi, 0x1000);
    } else {
        perror("mmap DSI0");
    }

    close(fd);
    return 0;
}

static int cmd_torch(int on, int ma) {
    int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (fd < 0) { perror("/dev/mem"); return 1; }

    int ch = spmi_find_ppid(fd, 0x5D300U);
    if (ch < 0) {
        fprintf(stderr, "kunzite-hwctl: flash LED PPID 0x5D300 not found\n");
        close(fd);
        return 2;
    }

    uint8_t ptype = 0, psub = 0;
    if (spmi_obs_read8(fd, ch, 0x04, &ptype) != 0 || spmi_obs_read8(fd, ch, 0x05, &psub) != 0) {
        fprintf(stderr, "kunzite-hwctl: failed to read flash LED ID\n");
        close(fd);
        return 3;
    }
    if (ptype != 0x18 || (psub != 0x04 && psub != 0x03 && psub != 0x07)) {
        fprintf(stderr, "kunzite-hwctl: unexpected flash LED TYPE=0x%02x SUBTYPE=0x%02x\n", ptype, psub);
        close(fd);
        return 4;
    }

    int is_4ch = (psub == 0x07);
    uint8_t reg_timer  = is_4ch ? 0x3E : 0x40;
    uint8_t reg_itarg  = is_4ch ? 0x42 : 0x43;
    uint8_t reg_moden  = 0x46;
    uint8_t reg_ires   = is_4ch ? 0x49 : 0x47;
    uint8_t reg_strobe = is_4ch ? 0x4A : 0x49;
    uint8_t reg_chen   = is_4ch ? 0x4E : 0x4C;

    if (on < 0) {
        /* status */
        uint8_t men = 0, cen = 0;
        spmi_obs_read8(fd, ch, reg_moden, &men);
        spmi_obs_read8(fd, ch, reg_chen, &cen);
        printf("%d\n", ((men & 0x80) && (cen & 0x03)) ? 1 : 0);
        close(fd);
        return 0;
    }

    int rc = 0;
    if (!on) {
        rc |= spmi_ch_write8(fd, ch, reg_chen, 0x00);
        rc |= spmi_ch_write8(fd, ch, reg_moden, 0x00);
    } else {
        if (ma < 25) ma = 25;
        if (ma > 350) ma = 350;
        /* Each channel gets half of total mA in 5 mA steps (1..35 => 5..175 mA per LED) */
        uint8_t code = (uint8_t)(ma / 10);
        if (code < 1) code = 1;
        if (code > 35) code = 35;

        /* Disable first before changing config */
        rc |= spmi_ch_write8(fd, ch, reg_chen, 0x00);
        /* 5 mA resolution for channels 0 and 1 */
        rc |= spmi_ch_write8(fd, ch, reg_ires, is_4ch ? 0x0F : 0x3F);
        /* Continuous torch mode (bit 7 = 0 -> timer disabled) */
        rc |= spmi_ch_write8(fd, ch, reg_timer + 0, 0x00);
        rc |= spmi_ch_write8(fd, ch, reg_timer + 1, 0x00);
        /* Target current */
        rc |= spmi_ch_write8(fd, ch, reg_itarg + 0, code);
        rc |= spmi_ch_write8(fd, ch, reg_itarg + 1, code);
        /* Software strobe */
        rc |= spmi_ch_write8(fd, ch, reg_strobe + 0, 0x00);
        rc |= spmi_ch_write8(fd, ch, reg_strobe + 1, 0x00);
        /* Enable module & channels 0+1 (torch_0 + torch_1) */
        rc |= spmi_ch_write8(fd, ch, reg_moden, 0x80);
        usleep(500);
        rc |= spmi_ch_write8(fd, ch, reg_chen, 0x03);
    }

    close(fd);
    if (rc != 0) {
        fprintf(stderr, "kunzite-hwctl: SPMI write failed (rc=%d)\n", rc);
        return 5;
    }

    FILE *sf = fopen("/run/kunzite-torch", "w");
    if (sf) { fprintf(sf, "%d\n", on ? 1 : 0); fclose(sf); }
    return 0;
}

static int send_dsi_brightness_raw(int raw12) {
    if (raw12 < 0x030) raw12 = 0x030; /* Never turn AMOLED completely black by accident */
    if (raw12 > 0xFFF) raw12 = 0xFFF;

    int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (fd < 0) { perror("/dev/mem"); return 1; }

    volatile uint32_t *dsi = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, DSI0_BASE);
    volatile uint8_t  *dma = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, DSI_DMA_SCRATCH);
    close(fd);
    if (dsi == MAP_FAILED || dma == MAP_FAILED) {
        perror("mmap DSI/DMA");
        return 2;
    }

    /* Qualcomm DSI 6G v2.x uses DSI_6G_REG_SHIFT = +4:
     *   0x04 = CTRL, 0x08 = STATUS0, 0x3C = CMD_DMA_CTRL, 0x48 = DMA_BASE,
     *   0x4C = DMA_LEN, 0x84 = TRIG_CTRL, 0x90 = TRIG_DMA, 0x110 = INTR_CTRL
     */
    uint32_t orig_ctrl = dsi[0x04 / 4];
    if ((orig_ctrl & 1U) == 0) {
        fprintf(stderr, "kunzite-hwctl: DSI0 is not enabled (CTRL=0x%08x)\n", orig_ctrl);
        munmap((void *)dma, 0x1000);
        munmap((void *)dsi, 0x1000);
        return 3;
    }

    /* Build MSM DSI Long Write DCS 0x51 packet (12-bit big-endian: [0x51, hi, lo]) */
    dma[0] = 0x03; /* WC low = 3 bytes */
    dma[1] = 0x00; /* WC high */
    dma[2] = 0x39; /* MIPI_DSI_DCS_LONG_WRITE */
    dma[3] = 0xC0; /* Last packet (bit7) | Long packet (bit6) */
    dma[4] = 0x51; /* MIPI_DCS_SET_DISPLAY_BRIGHTNESS */
    dma[5] = (uint8_t)((raw12 >> 8) & 0x0F);
    dma[6] = (uint8_t)(raw12 & 0xFF);
    dma[7] = 0x00;
    dsb_sy();

    uint32_t orig_dma_ctrl = dsi[0x3C / 4];

    /* Wait until CMD DMA engine is idle (STATUS0 bit 0) */
    for (int i = 0; i < 200; i++) {
        if ((dsi[0x08 / 4] & 1U) == 0) break;
        usleep(100);
    }

    /* Clear CMD_MODE_DMA_DONE_STAT (INTR_CTRL bit 0) before triggering */
    dsi[0x110 / 4] = (dsi[0x110 / 4] & ~0x1U) | 0x1U;
    /* Keep FROM_FRAME_BUFFER (bit 28) set; use HS mode (bit 26 = 0) during Video Mode BLLP */
    dsi[0x3C / 4] = 0x10000000U;
    /* Ensure CMD_MODE_EN (bit 2) is set while preserving Video Mode */
    if ((orig_ctrl & (1U << 2)) == 0) {
        dsi[0x04 / 4] = orig_ctrl | (1U << 2);
    }
    dsb_sy();

    dsi[0x48 / 4] = (uint32_t)DSI_DMA_SCRATCH; /* REG_DSI_DMA_BASE */
    dsi[0x4C / 4] = 8U;                        /* REG_DSI_DMA_LEN */
    dsb_sy();
    dsi[0x90 / 4] = 1U;                        /* REG_DSI_TRIG_DMA */
    dsb_sy();

    /* Wait for CMD_MODE_DMA_DONE_STAT (bit 0) or STATUS0 idle */
    int done = 0;
    for (int i = 0; i < 500; i++) {
        if (dsi[0x110 / 4] & 1U) { done = 1; break; }
        usleep(100);
    }
    /* Clear DONE status bit */
    dsi[0x110 / 4] = (dsi[0x110 / 4] & ~0x1U) | 0x1U;

    /* Restore CMD_DMA_CTRL and CTRL */
    dsi[0x3C / 4] = orig_dma_ctrl;
    if ((orig_ctrl & (1U << 2)) == 0) {
        dsi[0x04 / 4] = orig_ctrl;
    }
    dsb_sy();

    munmap((void *)dma, 0x1000);
    munmap((void *)dsi, 0x1000);
    if (!done) {
        fprintf(stderr, "kunzite-hwctl: DSI DMA_DONE timeout\n");
        return 4;
    }
    return 0;
}

/* ---------- Battery Fuel Gauge (mpc8011b @ I2C 0x55 on TLMM GPIO 32/33) + PM7250B SCHG ---------- */
typedef struct {
    volatile uint32_t *sda_cfg, *sda_io;
    volatile uint32_t *scl_cfg, *scl_io;
    uint32_t orig_sda, orig_scl;
} bb_i2c_t;

static void bb_delay(void) { usleep(10); }
static void bb_sda_hi(bb_i2c_t *b) { *b->sda_cfg = 0x003; dsb_sy(); }
static void bb_sda_lo(bb_i2c_t *b) { *b->sda_io = 0; *b->sda_cfg = 0x203; dsb_sy(); }
static void bb_scl_hi(bb_i2c_t *b) { *b->scl_cfg = 0x003; dsb_sy(); }
static void bb_scl_lo(bb_i2c_t *b) { *b->scl_io = 0; *b->scl_cfg = 0x203; dsb_sy(); }
static int  bb_sda_rd(bb_i2c_t *b) { return (int)(*b->sda_io & 1U); }

static void bb_start(bb_i2c_t *b) { bb_sda_hi(b); bb_scl_hi(b); bb_delay(); bb_sda_lo(b); bb_delay(); bb_scl_lo(b); bb_delay(); }
static void bb_stop(bb_i2c_t *b)  { bb_sda_lo(b); bb_delay(); bb_scl_hi(b); bb_delay(); bb_sda_hi(b); bb_delay(); }

static int bb_write_byte(bb_i2c_t *b, uint8_t byte) {
    for (int i = 7; i >= 0; i--) {
        if ((byte >> i) & 1) bb_sda_hi(b); else bb_sda_lo(b);
        bb_delay(); bb_scl_hi(b); bb_delay(); bb_scl_lo(b); bb_delay();
    }
    bb_sda_hi(b); bb_delay(); bb_scl_hi(b); bb_delay();
    int ack = (bb_sda_rd(b) == 0);
    bb_scl_lo(b); bb_delay();
    return ack;
}

static uint8_t bb_read_byte(bb_i2c_t *b, int ack) {
    uint8_t v = 0;
    bb_sda_hi(b);
    for (int i = 7; i >= 0; i--) {
        bb_delay(); bb_scl_hi(b); bb_delay();
        if (bb_sda_rd(b)) v |= (1U << i);
        bb_scl_lo(b); bb_delay();
    }
    if (ack) bb_sda_lo(b); else bb_sda_hi(b);
    bb_delay(); bb_scl_hi(b); bb_delay(); bb_scl_lo(b); bb_delay();
    bb_sda_hi(b);
    return v;
}

static int bb_read_reg16(bb_i2c_t *b, uint8_t reg, uint16_t *out) {
    bb_start(b);
    if (!bb_write_byte(b, (uint8_t)(FG_I2C_ADDR << 1))) { bb_stop(b); return 0; }
    if (!bb_write_byte(b, reg)) { bb_stop(b); return 0; }
    bb_start(b);
    if (!bb_write_byte(b, (uint8_t)((FG_I2C_ADDR << 1) | 1))) { bb_stop(b); return 0; }
    uint8_t lo = bb_read_byte(b, 1);
    uint8_t hi = bb_read_byte(b, 0);
    bb_stop(b);
    *out = (uint16_t)lo | ((uint16_t)hi << 8);
    return 1;
}

static int cmd_battery(void) {
    int fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
    if (fd < 0) { perror("/dev/mem"); return 1; }

    volatile uint32_t *m_sda = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, TLMM_BASE + (uint64_t)FG_GPIO_SDA * 0x1000);
    volatile uint32_t *m_scl = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, TLMM_BASE + (uint64_t)FG_GPIO_SCL * 0x1000);
    if (m_sda == MAP_FAILED || m_scl == MAP_FAILED) {
        perror("mmap TLMM FG");
        close(fd);
        return 2;
    }

    bb_i2c_t b = { m_sda, m_sda + 1, m_scl, m_scl + 1, *m_sda, *m_scl };
    uint16_t vbat = 0, temp_dk = 0, rm = 0, ibat_u = 0, soc = 0;
    int ok = bb_read_reg16(&b, 0x08, &vbat);
    if (ok) {
        bb_read_reg16(&b, 0x06, &temp_dk);
        bb_read_reg16(&b, 0x10, &rm);
        bb_read_reg16(&b, 0x14, &ibat_u);
        bb_read_reg16(&b, 0x2C, &soc);
    }
    *m_sda = b.orig_sda;
    *m_scl = b.orig_scl;
    dsb_sy();
    munmap((void *)m_sda, 0x1000);
    munmap((void *)m_scl, 0x1000);

    /* Read PM7250B SCHG USB & charger status via safe SPMI Observer */
    int usb_in = 0, chg_st = 0;
    int ch_chgr = spmi_find_ppid(fd, 0x81000U);
    int ch_usb  = spmi_find_ppid(fd, 0x81300U);
    if (ch_chgr >= 0) {
        uint8_t s1 = 0;
        if (spmi_obs_read8(fd, ch_chgr, 0x06, &s1) == 0) chg_st = s1 & 0x07;
    }
    if (ch_usb >= 0) {
        uint8_t rt = 0;
        if (spmi_obs_read8(fd, ch_usb, 0x10, &rt) == 0) usb_in = (rt >> 4) & 1;
    }
    close(fd);

    if (!ok) {
        fprintf(stderr, "kunzite-hwctl: mpc8011b fuel gauge read failed\n");
        return 3;
    }
    if (soc > 100) soc = 100;
    int ibat = (int)(int16_t)ibat_u;
    double temp_c = (temp_dk * 0.1) - 273.15;
    const char *state = "Discharging";
    if (soc >= 100 && usb_in) state = "Full";
    else if (usb_in && (chg_st >= 1 && chg_st <= 4)) state = "Charging";
    else if (ibat > 20) state = "Charging";

    printf("soc=%u vbat=%u ibat=%d temp=%.1f rm=%u usb=%d chg=%d state=%s\n",
           soc, vbat, ibat, temp_c, rm, usb_in, chg_st, state);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s probe | battery | torch on [mA]|off|status | brightness <5..100>|raw <48..4095>|status\n", argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "probe") == 0) {
        return cmd_probe();
    }
    if (strcmp(argv[1], "battery") == 0) {
        return cmd_battery();
    }
    if (strcmp(argv[1], "torch") == 0 && argc >= 3) {
        if (strcmp(argv[2], "on") == 0) {
            int ma = (argc >= 4) ? atoi(argv[3]) : 150;
            return cmd_torch(1, ma);
        }
        if (strcmp(argv[2], "off") == 0) return cmd_torch(0, 0);
        if (strcmp(argv[2], "status") == 0) return cmd_torch(-1, 0);
    }
    if (strcmp(argv[1], "brightness") == 0 && argc >= 3) {
        if (strcmp(argv[2], "status") == 0) {
            int pct = 60;
            FILE *f = fopen("/run/kunzite-brightness", "r");
            if (f) { fscanf(f, "%d", &pct); fclose(f); }
            printf("%d\n", pct);
            return 0;
        }
        if (strcmp(argv[2], "raw") == 0 && argc >= 4) {
            return send_dsi_brightness_raw(atoi(argv[3]));
        }
        int pct = atoi(argv[2]);
        if (pct < 5) pct = 5;
        if (pct > 100) pct = 100;
        /* Perceptual curve: 5% -> ~80, 50% -> ~1100, 100% -> 4095 */
        int raw = 48 + (pct * pct * 4047) / 10000;
        int rc = send_dsi_brightness_raw(raw);
        if (rc == 0) {
            FILE *f = fopen("/run/kunzite-brightness", "w");
            if (f) { fprintf(f, "%d\n", pct); fclose(f); }
        }
        return rc;
    }
    fprintf(stderr, "Invalid command\n");
    return 1;
}
