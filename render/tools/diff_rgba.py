#!/usr/bin/env python3
"""比对两份 renderBlend 原始 RGBA (同包围盒): 打印差异统计与差异像素的外接框, 可选写差异图 PNG.

用法: diff_rgba.py <a.rgba> <b.rgba> <w> <h> [diff.png]
差异图: 灰底, 有差异的像素按 max|d| 着色 (红=大, 黄=小), 便于定位哪一层.
"""
import struct
import sys
import zlib

a = open(sys.argv[1], "rb").read()
b = open(sys.argv[2], "rb").read()
w, h = int(sys.argv[3]), int(sys.argv[4])
assert len(a) == len(b) == w * h * 4, (len(a), len(b), w * h * 4)
xs, ys, n, mx = [], [], 0, 0
chan = [0, 0, 0, 0]
out = bytearray(w * h * 3)
for i in range(w * h):
    d = [abs(a[i * 4 + c] - b[i * 4 + c]) for c in range(4)]
    m = max(d)
    g = (a[i * 4 + 3] + b[i * 4 + 3]) // 8
    out[i * 3:i * 3 + 3] = bytes((g, g, g))
    if m:
        n += 1
        mx = max(mx, m)
        for c in range(4):
            chan[c] += d[c] > 0
        xs.append(i % w)
        ys.append(i // w)
        out[i * 3:i * 3 + 3] = bytes((255, 255 if m < 8 else 0, 0))
print(f"diff px {n}/{w*h} ({100*n/(w*h):.3f}%), max {mx}, per-channel RGBA {chan}")
if n:
    print(f"diff bbox x {min(xs)}..{max(xs)}, y {min(ys)}..{max(ys)}")
if len(sys.argv) > 5 and n:
    raw = b"".join(b"\x00" + bytes(out[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + \
        chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    open(sys.argv[5], "wb").write(png)
