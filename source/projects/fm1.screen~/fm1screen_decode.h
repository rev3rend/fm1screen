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
#define FS_BLOCK 7350            /* samples a block (a half screen), 6 a second at 44.1 kHz */
#define FS_PAL 8                 /* the palette's first word */
#define FS_PIX 24                /* the pixels' first word */
#define FS_NPIX 7200             /* 120 rows x 60 words */
#define FS_SUM (FS_PIX + FS_NPIX)   /* the Fletcher-32's two words */
#define FS_NEED (FS_SUM + 2)     /* words of a block a decoder needs (the rest is padding) */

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

/* the checked-out block's half into an ARGB char image (4 bytes a pixel, A R G B; rowstride bytes a row; the image's
 * row 0 is the screen's top) */
void fs_draw(const fs_chan_t *c, uint8_t *argb, long rowstride);

#endif
