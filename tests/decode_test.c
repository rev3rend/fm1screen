/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 R. Luke DuBois */
/* The decoder core (fm1screen_decode.c) against streams from tests/make_stream.py (an encoder written from
 * docs/FORMAT.md): every sample goes the way Max gets it (int16 / 32768 as a double), every frame must draw exactly
 * the encoder's picture; a damaged block is dropped, a gap in the recording is got over.
 *   decode_test CLEAN.wav CLEAN.argb DAMAGED.wav DAMAGED.argb [REAL.wav]
 * REAL.wav (optional): a recording from an FM-1 (2 channels: its 3 and 4; or 4): its blocks are counted. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../source/projects/fm1.screen~/fm1screen_decode.h"

static int fails;
static void check(const char *what, int ok)
{
    printf("%-78s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}

static unsigned char *slurp(const char *path, long *n)
{
    FILE *f = fopen(path, "rb");
    unsigned char *b;
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = malloc((size_t)*n);
    if (fread(b, 1, (size_t)*n, f) != (size_t)*n) {
        fclose(f);
        free(b);
        return NULL;
    }
    fclose(f);
    return b;
}

/* a 16-bit PCM WAV's data: channels a and a + 1 (the FM-1's 3 and 4) */
static long wav(const char *path, short **l, short **r)
{
    long n, i, off = 12, frames = 0, ch = 0;
    unsigned char *b = slurp(path, &n);
    if (!b)
        return -1;
    while (off + 8 <= n) {
        long len = b[off + 4] | b[off + 5] << 8 | b[off + 6] << 16 | (long)b[off + 7] << 24;
        if (!memcmp(b + off, "fmt ", 4))
            ch = b[off + 10];
        if (!memcmp(b + off, "data", 4)) {
            long a = ch == 4 ? 2 : 0;
            const short *d = (const short *)(b + off + 8);
            frames = len / (2 * ch);
            *l = malloc(sizeof(short) * (size_t)frames);
            *r = malloc(sizeof(short) * (size_t)frames);
            for (i = 0; i < frames; i++) {
                (*l)[i] = d[i * ch + a];
                (*r)[i] = d[i * ch + a + 1];
            }
            break;
        }
        off += 8 + len + (len & 1);
    }
    free(b);
    return frames;
}

static unsigned char img[240 * 240 * 4];

/* decode a stream; after each frame's two halves, compare with picture k of want (frames in order) */
static void run(const char *name, const char *wavp, const char *argbp, int damaged)
{
    short *l = NULL, *r = NULL;
    long n = wav(wavp, &l, &r), wn, i, k = 0, match = 0, frames_out = 0;
    unsigned char *want = slurp(argbp, &wn);
    fs_chan_t c[2];
    int got[2] = {0, 0}, bad = 0;
    unsigned last_frame = 0;
    char t[160];
    if (n <= 0 || !want) {
        check(name, 0);
        return;
    }
    fs_chan_init(&c[0]);
    fs_chan_init(&c[1]);
    memset(img, 0, sizeof img);
    for (i = 0; i < n; i++) {
        int h, res[2];
        res[0] = fs_chan_push(&c[0], fs_word(l[i] / 32768.0));   /* (Core Audio's float, then Max's double) */
        res[1] = fs_chan_push(&c[1], fs_word((double)(float)(r[i] / 32768.0f)));
        for (h = 0; h < 2; h++) {
            if (res[h] == 1) {
                fs_draw(&c[h], img, 240 * 4);
                got[fs_half(&c[h])] = 1;
                last_frame = fs_frame(&c[h]);
            }
            bad += res[h] == -1;
        }
        if (got[0] && got[1]) {                          /* a whole frame: which picture is it? */
            k = (long)last_frame - 100;
            frames_out++;
            if (k >= 0 && (k + 1) * 240 * 240 * 4 <= wn && !memcmp(img, want + k * 240 * 240 * 4, sizeof img))
                match++;
            got[0] = got[1] = 0;
        }
    }
    snprintf(t, sizeof t, "%s: %ld whole frames, %ld drawn exactly as encoded, %d blocks failed", name, frames_out, match,
             bad);
    if (!damaged)
        check(t, frames_out == wn / (240 * 240 * 4) && match == frames_out && bad == 0);
    else                                                 /* frame 1: top damaged; frame 3: both halves cut */
        check(t, match == frames_out && frames_out == wn / (240 * 240 * 4) - 2 && bad == 3 &&
                     c[0].good + c[1].good == 2u * (unsigned)frames_out + 1u);
    free(l);
    free(r);
    free(want);
}

int main(int argc, char **argv)
{
    static const char *const NAME[] = {"4-bit", "1-bit", "2-bit", "4-bit, 1-bit and 2-bit in turn"};
    static const char *const FILE_[] = {"b4", "b1", "b2", "mix"};
    char wp[512], ap[512], t[160];
    int k;
    if (argc < 2) {
        fprintf(stderr, "usage: decode_test DIR [REAL.wav]   (DIR: make_stream.py's b4, b1, b2, mix _clean / _damaged)\n");
        return 2;
    }
    {   /* the words: every int16 through float and double, back exactly */
        long v, bad = 0;
        for (v = -32768; v < 32768; v++)
            bad += fs_word((double)(float)(v / 32768.0f)) != (uint16_t)v || fs_word(v / 32768.0) != (uint16_t)v;
        check("every 16-bit word survives int16 / 32768 as float and as double", bad == 0);
    }
    for (k = 0; k < 4; k++) {
        snprintf(wp, sizeof wp, "%s/%s_clean.wav", argv[1], FILE_[k]);
        snprintf(ap, sizeof ap, "%s/%s_clean.argb", argv[1], FILE_[k]);
        snprintf(t, sizeof t, "%s, clean", NAME[k]);
        run(t, wp, ap, 0);
        snprintf(wp, sizeof wp, "%s/%s_damaged.wav", argv[1], FILE_[k]);
        snprintf(ap, sizeof ap, "%s/%s_damaged.argb", argv[1], FILE_[k]);
        snprintf(t, sizeof t, "%s, a damaged word and a gap", NAME[k]);
        run(t, wp, ap, 1);
    }
    {   /* a version this decoder does not know: not a block (no count, no picture) */
        fs_chan_t c;
        static const uint16_t W[] = {0x464D, 0x3120, 0x5343, 0x524E, 4u << 8, 0, 0, 120};
        unsigned i, any = 0;
        fs_chan_init(&c);
        for (i = 0; i < 8u; i++)
            any |= (unsigned)fs_chan_push(&c, W[i]);
        for (i = 0; i < 9000u; i++)
            any |= (unsigned)fs_chan_push(&c, 0);
        check("a version it does not know (4): skipped, nothing counted", !any && !c.good && !c.bad);
    }
    if (argc > 2) {
        short *l = NULL, *r = NULL;
        long n = wav(argv[2], &l, &r), i;
        fs_chan_t c[2];
        fs_chan_init(&c[0]);
        fs_chan_init(&c[1]);
        for (i = 0; i < n; i++) {
            fs_chan_push(&c[0], fs_word(l[i] / 32768.0));
            fs_chan_push(&c[1], fs_word(r[i] / 32768.0));
        }
        snprintf(t, sizeof t, "a recording from the FM-1: %u + %u blocks, %u + %u failed", c[0].good, c[1].good,
                 c[0].bad, c[1].bad);
        check(t, n > 0 && c[0].good > 0 && c[1].good > 0);
        free(l);
        free(r);
    }
    puts(fails ? "DECODE TEST FAILED" : "decode test passed");
    return fails != 0;
}
