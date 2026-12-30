/* Copyright (c) 2026 hors<horsicq@gmail.com>
 * SPDX-License-Identifier: MIT */
#ifndef XXDECOMPILER_UTF8_H
#define XXDECOMPILER_UTF8_H

/* Non-ASCII identifier classification shared by managed languages and Python. */
enum { XDC_XID_START = 8, XDC_XID_CONTINUE = 16 };
uint32_t xdc_identifier_flags(uint32_t cp);

/* Decode one non-ASCII scalar. Java metadata may encode a supplementary
 * character as two modified UTF-8 surrogate code units. */
static inline size_t xdc_nonascii_scalar(const char *text, size_t size, bool java, uint32_t *point)
{
    const unsigned char *p = (const unsigned char *)text;
    uint32_t cp;
    size_t i, width;
    if (!size || p[0] < 0xc2 || p[0] > 0xf4) return 0;
    width = p[0] < 0xe0 ? 2 : p[0] < 0xf0 ? 3 : 4;
    if (size < width) return 0;
    cp = p[0] & (0x7fu >> width);
    for (i = 1; i < width; ++i) {
        if ((p[i] & 0xc0) != 0x80) return 0;
        cp = (cp << 6) | (p[i] & 63);
    }
    if ((width == 3 && cp < 0x800) || (width == 4 && cp < 0x10000) || cp > 0x10ffff) return 0;
    if (cp >= 0xd800 && cp <= 0xdfff) {
        if (!java || cp >= 0xdc00 || size < 6 || p[3] != 0xed || (p[4] & 0xf0) != 0xb0 || (p[5] & 0xc0) != 0x80) return 0;
        cp = 0x10000 + ((cp - 0xd800) << 10) + ((p[4] & 15u) << 6) + (p[5] & 63u);
        width = 6;
    }
    *point = cp;
    return width;
}
#endif
