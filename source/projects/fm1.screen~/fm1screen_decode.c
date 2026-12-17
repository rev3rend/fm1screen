/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 R. Luke DuBois */
#include "fm1screen_decode.h"

#include <math.h>
#include <string.h>

static const uint64_t SYNC = 0x464D31205343524EULL;   /* 0x464D 0x3120 0x5343 0x524E, "FM1 SCRN", oldest word high */

void fs_chan_init(fs_chan_t *c) { memset(c, 0, sizeof *c); }

uint16_t fs_word(double sample)
{
    long v = lrint(sample * 32768.0);
    return (uint16_t)(v & 0xFFFF);
}

static int fs_check(const uint16_t *b)
{
    uint32_t i, s1 = 0, s2 = 0, half = b[4] & 0xFFu, sum = fs_need(b[4] >> 8) - 2u;
    if (!fs_need(b[4] >> 8) || half > 1u || b[6] != 120u * half || b[7] != 120u)
        return 0;
    for (i = 4; i < sum; i++) {
        s1 = (s1 + b[i]) % 65535u;
        s2 = (s2 + s1) % 65535u;
    }
    return b[sum] == s1 && b[sum + 1] == s2;
}

int fs_chan_push(fs_chan_t *c, uint16_t w)
{
    if (!c->pos) {                                       /* looking for the sync */
        c->hist = c->hist << 16 | w;
        if (c->hist != SYNC)
            return 0;
        c->buf[0] = 0x464D;
        c->buf[1] = 0x3120;
        c->buf[2] = 0x5343;
        c->buf[3] = 0x524E;
        c->pos = 4;
        c->hist = 0;
        return 0;
    }
    c->buf[c->pos++] = w;
    c->hist = c->hist << 16 | w;
    if (c->hist == SYNC && c->pos >= 8u) {               /* a sync inside a block: this one was cut short (a gap in
                                                          * the recording); the next one starts here */
        c->bad++;
        c->buf[0] = 0x464D;
        c->buf[1] = 0x3120;
        c->buf[2] = 0x5343;
        c->buf[3] = 0x524E;
        c->pos = 4;
        c->hist = 0;
        return -1;
    }
    if (c->pos == 5u && !fs_need(w >> 8)) {             /* a version this decoder does not know: not a block */
        c->pos = 0;
        return 0;
    }
    if (c->pos < 5u || c->pos < fs_need(c->buf[4] >> 8))
        return 0;
    c->pos = 0;                                          /* the block is read: look for the next sync */
    if (fs_check(c->buf)) {
        c->good++;
        return 1;
    }
    c->bad++;
    memset(c->buf, 0, 8 * sizeof c->buf[0]);             /* (fs_half / fs_frame of a bad block read 0) */
    return -1;
}

void fs_draw(const fs_chan_t *c, uint8_t *argb, long rowstride)
{
    uint8_t pal[16][3];
    uint32_t i, r, k, y0 = c->buf[6], bits = fs_bits(c), ncol = bits == 1u ? 2u : 16u;
    for (i = 0; i < ncol; i++) {
        uint32_t p = c->buf[FS_PAL + i];
        pal[i][0] = (uint8_t)((p >> 11) * 255u / 31u);
        pal[i][1] = (uint8_t)(((p >> 5) & 63u) * 255u / 63u);
        pal[i][2] = (uint8_t)((p & 31u) * 255u / 31u);
    }
    for (r = 0; r < 120u; r++) {
        uint8_t *d = argb + (long)(y0 + r) * rowstride;
        uint32_t per = 16u / bits, wpr = 240u / per;    /* pixels a word, words a row */
        const uint16_t *s = &c->buf[(bits == 1u ? FS_PIX2 : FS_PIX1) + r * wpr];
        for (i = 0; i < wpr; i++)
            for (k = 0; k < per; k++) {
                const uint8_t *q = pal[(s[i] >> (16u - bits * (k + 1u))) & ((1u << bits) - 1u)];
                d[0] = 255;
                d[1] = q[0];
                d[2] = q[1];
                d[3] = q[2];
                d += 4;
            }
    }
}
