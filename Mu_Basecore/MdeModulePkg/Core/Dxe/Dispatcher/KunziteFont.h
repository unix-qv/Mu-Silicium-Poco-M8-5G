#ifndef KUNZITE_STATUS_FONT_H
#define KUNZITE_STATUS_FONT_H

// Uppercase and hexadecimal digits, five rows of five pixels, top left first.
#define KUNZITE_STATUS_GLYPHS(glyph) \
    glyph(0x0e8d62e) /* 0 */ \
    glyph(0x046108e) /* 1 */ \
    glyph(0x0e8991f) /* 2 */ \
    glyph(0x1e0b83e) /* 3 */ \
    glyph(0x1297c42) /* 4 */ \
    glyph(0x1f8783e) /* 5 */ \
    glyph(0x0e87a2e) /* 6 */ \
    glyph(0x1f11108) /* 7 */ \
    glyph(0x0e8ba2e) /* 8 */ \
    glyph(0x0e8bc2e) /* 9 */ \
    glyph(0x0020080) /* : */ \
    glyph(0x0000000) /* ; */ \
    glyph(0x0000000) /* < */ \
    glyph(0x0000000) /* = */ \
    glyph(0x0000000) /* > */ \
    glyph(0x0000000) /* ? */ \
    glyph(0x0000000) /* @ */ \
    glyph(0x0e8fe31) /* A */ \
    glyph(0x1e8fa3e) /* B */ \
    glyph(0x0f8420f) /* C */ \
    glyph(0x1e8c63e) /* D */ \
    glyph(0x1f87a1f) /* E */ \
    glyph(0x1f87a10) /* F */ \
    glyph(0x0f85e2f) /* G */ \
    glyph(0x118fe31) /* H */ \
    glyph(0x0e2108e) /* I */ \
    glyph(0x0710a4c) /* J */ \
    glyph(0x1197251) /* K */ \
    glyph(0x108421f) /* L */ \
    glyph(0x11dd631) /* M */ \
    glyph(0x11cd671) /* N */ \
    glyph(0x0e8c62e) /* O */ \
    glyph(0x1e8fa10) /* P */ \
    glyph(0x0e8d64d) /* Q */ \
    glyph(0x1e8fa51) /* R */ \
    glyph(0x0f8383e) /* S */ \
    glyph(0x1f21084) /* T */ \
    glyph(0x118c62e) /* U */ \
    glyph(0x118c544) /* V */ \
    glyph(0x118d771) /* W */ \
    glyph(0x1151151) /* X */ \
    glyph(0x1151084) /* Y */ \
    glyph(0x1f1111f) /* Z */

#ifndef __ASSEMBLER__


#define KUNZITE_C_GLYPH(value) value,
static const UINT32 kunzite_status_font[] = {KUNZITE_STATUS_GLYPHS(KUNZITE_C_GLYPH)};
#undef KUNZITE_C_GLYPH

// The caller supplies 25 scanlines and up to 840 pixels of reserved framebuffer.
static inline void kunzite_draw_text(volatile UINT32 *frame, const char *message, UINT32 color)
{
    enum { stride = 1080, scale = 5, length_limit = 28, cell = 6 * scale };
    for (unsigned y = 0; y < 5 * scale; ++y) {
        volatile UINT32 *line = frame + y * stride;
        unsigned column = 0;
        for (; column < length_limit && message[column]; ++column) {
            unsigned ch = (unsigned char)message[column];
            UINT32 glyph = ch >= '0' && ch <= 'Z' ? kunzite_status_font[ch - '0'] : 0;
            for (unsigned x = 0; x < cell; ++x) {
                unsigned bit = 24 - (y / scale) * 5 - (x / scale < 5 ? x / scale : 4);
                line[column * cell + x] = x < 5 * scale && ((glyph >> bit) & 1) ? color : 0xff000000;
            }
        }
        for (unsigned x = column * cell; x < length_limit * cell; ++x)
            line[x] = 0xff000000;
        for (UINTN address = (UINTN)line & ~(UINTN)31;
             address < (UINTN)(line + length_limit * cell); address += 32)
            __asm__ volatile ("dc cvac, %0" :: "r"(address) : "memory");
    }
    __asm__ volatile ("dsb sy" ::: "memory");
}
#endif
#endif
