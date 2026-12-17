#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 R. Luke DuBois
"""An FM-1 screen stream encoder written from docs/FORMAT.md alone (not from the firmware's code), for the tests:
known pictures in, a 2-channel 16-bit 44.1 kHz WAV out (the FM-1's channels 3 and 4), and the pictures as raw ARGB.

  make_stream.py OUT.wav OUT.argb [--frames N] [--damage]
    --damage: frame 1's top half gets one word changed after its checksum; 1000 samples are lost from both channels
              in frame 3 (a recording's gap): the decoder must drop those blocks and pick up the next ones.
OUT.argb: N pictures of 240 x 240 x 4 bytes (A R G B), the screens as the decoder should draw them."""
import struct
import sys
import wave

SYNC = [0x464D, 0x3120, 0x5343, 0x524E]
BLOCK = 7350

# 16 colours as RGB565, some the same (as the FM-1's theme tokens can be)
PAL = [0x0841, 0x18E3, 0xF79B, 0xFD45, 0x66BC, 0xB554, 0x7369, 0x39A6, 0xCC44, 0x2104, 0x0841, 0xF904, 0x41C5, 0xD69A,
       0x3166, 0x2945]


def picture(f):
    """frame f's picture as palette indices: stripes, a moving box and a gradient of indices, all 16 used"""
    img = []
    for y in range(240):
        for x in range(240):
            v = (x // 15 + y // 15 + f) % 16
            if (x - 8 * f) % 240 < 40 and 100 <= y < 140:
                v = 15 - v
            img.append(v)
    return img


def block(img, half, frame):
    w = SYNC + [1 << 8 | half, frame & 0xFFFF, 120 * half, 120] + PAL
    for r in range(120):
        row = img[(120 * half + r) * 240:(120 * half + r + 1) * 240]
        for i in range(60):
            p = row[4 * i:4 * i + 4]
            w.append(p[0] << 12 | p[1] << 8 | p[2] << 4 | p[3])
    s1 = s2 = 0
    for x in w[4:]:
        s1 = (s1 + x) % 65535
        s2 = (s2 + s1) % 65535
    w += [s1, s2]
    w += [0] * (BLOCK - len(w))
    return w


def rgb(c):
    return ((c >> 11) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31)


def main():
    out_wav, out_argb = sys.argv[1], sys.argv[2]
    n = int(sys.argv[sys.argv.index("--frames") + 1]) if "--frames" in sys.argv else 3
    damage = "--damage" in sys.argv
    ch3, ch4 = [0] * 1234, [0] * 1234                    # silence first: the decoder must find the sync
    with open(out_argb, "wb") as a:
        for f in range(n):
            img = picture(f)
            b3, b4 = block(img, 0, f + 100), block(img, 1, f + 100)
            if damage and f == 1:
                b3[500] ^= 0x0010
            if damage and f == 3:
                b3, b4 = b3[:3000] + b3[4000:], b4[:3000] + b4[4000:]
            ch3 += b3
            ch4 += b4
            a.write(bytes(v for i in img for v in (255,) + rgb(PAL[i])))
    w = wave.open(out_wav, "wb")
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(44100)
    w.writeframes(b"".join(struct.pack("<hh", (x ^ 0x8000) - 0x8000, (y ^ 0x8000) - 0x8000) for x, y in zip(ch3, ch4)))
    w.close()


if __name__ == "__main__":
    main()
