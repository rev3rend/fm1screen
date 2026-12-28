/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 R. Luke DuBois */
/* The FM-1 screen stream's decoder core (docs/FORMAT.md): plain C, no Max, so it is tested on its own.
 * One fs_chan_t per audio channel (the FM-1's USB inputs 3 and 4); push each sample's 16-bit word; a block that
 * checks out (sync, header, Fletcher-32) can then be drawn into a 240 x 240 ARGB char image. */
#ifndef FM1SCREEN_DECODE_H
#define FM1SCREEN_DECODE_H

#include <stdint.h>

#define FS_W 240
#define FS_H 240
/* three kinds of block, told apart by the version in word 4's high byte:
 *   version 1, 4-bit: 7350 samples a block (6 frames a second), 16 colours at word 8, pixels from word 24, 7200 words
 *   version 2, 1-bit: 1838 samples a block (24 frames a second), the colours of 0 and 1 at words 8, 9, pixels from
 *                     word 10, 1800 words (16 pixels a word, the leftmost in the top bit)
 *   version 3, 2-bit: 3675 samples a block (12 frames a second), 4 colours at words 8..11, pixels from word 12, 3600
 *                     words (8 pixels a word, the leftmost in the top two bits) */
#define FS_PAL 8                 /* the colours' first word */
#define FS_PIX1 24               /* version 1: the pixels' first word, */
#define FS_NPIX1 7200            /* ... their words (120 rows x 60) */
#define FS_PIX2 10               /* version 2 */
#define FS_NPIX2 1800            /* (120 rows x 15) */
#define FS_PIX3 12               /* version 3 */
#define FS_NPIX3 3600            /* (120 rows x 30) */
#define FS_NEED (FS_PIX1 + FS_NPIX1 + 2)   /* the most words of a block a decoder needs (the rest is padding) */

typedef struct {
    uint16_t buf[FS_NEED];       /* the block being read, or the last one that checked out */
    uint32_t pos;                /* words of it read (0: looking for the sync) */
    uint64_t hist;               /* the last 4 words while looking for the sync */
    uint32_t good, bad;          /* blocks that checked out; blocks with a sync that did not */
} fs_chan_t;

void fs_chan_init(fs_chan_t *c);

/* one word in: 1 when it completed a block that checks out (fs_half, fs_frame, fs_draw read it), -1 when it completed
 * one that does not, 0 otherwise */
int fs_chan_push(fs_chan_t *c, uint16_t w);

/* a sample as a float or double (Core Audio's int16 / 32768, exact) -> its 16-bit word */
uint16_t fs_word(double sample);

static inline uint32_t fs_half(const fs_chan_t *c) { return c->buf[4] & 0xFFu; }
static inline uint32_t fs_frame(const fs_chan_t *c) { return c->buf[5]; }
static inline uint32_t fs_bits(const fs_chan_t *c)   /* bits a pixel: version 1 4, 2 1, 3 2 */
{
    uint32_t v = c->buf[4] >> 8u;
    return v == 2u ? 1u : v == 3u ? 2u : 4u;
}
static inline uint32_t fs_pix(uint32_t bits) { return bits == 1u ? FS_PIX2 : bits == 2u ? FS_PIX3 : FS_PIX1; }

/* the words a block of version v needs (sync to checksum), 0 for a version this decoder does not know */
static inline uint32_t fs_need(uint32_t v)
{
    return v == 1u ? FS_PIX1 + FS_NPIX1 + 2u : v == 2u ? FS_PIX2 + FS_NPIX2 + 2u : v == 3u ? FS_PIX3 + FS_NPIX3 + 2u : 0u;
}

/* the checked-out block's half into an ARGB char image (4 bytes a pixel, A R G B; rowstride bytes a row; the image's
 * row 0 is the screen's top) */
void fs_draw(const fs_chan_t *c, uint8_t *argb, long rowstride);

#endif
