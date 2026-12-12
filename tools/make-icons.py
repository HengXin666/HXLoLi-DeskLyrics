#!/usr/bin/env python3
"""由博客 logo (HXLoLi static/img/logo.png) 生成应用图标: 圆形头像右下角加主色音符角标, 输出各尺寸 PNG

用法: tools/make-icons.py [logo.png]   默认找 ../HXLoLi/static/img/logo.png
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ACCENT = (0xFF, 0x88, 0xFF, 255)  # 博客 --ifm-color-primary
DARK = (0x17, 0x15, 0x1A, 255)  # 暗色 --hx-surface-0
SIZES = [16, 22, 24, 32, 48, 64, 128, 256, 512]


def note(draw: ImageDraw.ImageDraw, cx: float, cy: float, s: float) -> None:
    """八分音符, s 为角标直径"""
    w = s * 0.075
    hx, hy = cx - s * 0.10, cy + s * 0.17  # 符头中心
    r = s * 0.13
    draw.ellipse([hx - r * 1.15, hy - r, hx + r * 1.15, hy + r], fill=DARK)
    sx = hx + r * 1.15 - w  # 符干贴着符头右侧
    top = cy - s * 0.28
    draw.rectangle([sx, top, sx + w, hy], fill=DARK)
    draw.polygon([(sx, top), (sx + s * 0.24, top + s * 0.10), (sx + s * 0.24, top + s * 0.22), (sx, top + s * 0.13)], fill=DARK)


def build(logo: Image.Image, size: int) -> Image.Image:
    big = 1024
    base = logo.convert("RGBA").resize((big, big), Image.LANCZOS)
    canvas = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    canvas.alpha_composite(base)
    d = ImageDraw.Draw(canvas)
    b = big * 0.32  # 角标直径
    x0, y0 = big - b - big * 0.01, big - b - big * 0.01
    ring = big * 0.028
    d.ellipse([x0 - ring, y0 - ring, x0 + b + ring, y0 + b + ring], fill=DARK)
    d.ellipse([x0, y0, x0 + b, y0 + b], fill=ACCENT)
    note(d, x0 + b / 2, y0 + b / 2, b)
    return canvas.resize((size, size), Image.LANCZOS)


def main() -> None:
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent / "HXLoLi/static/img/logo.png"
    logo = Image.open(src)
    out = ROOT / "assets/icons"
    for s in SIZES:
        p = out / f"hicolor/{s}x{s}/apps/hx-desk-lyrics.png"
        p.parent.mkdir(parents=True, exist_ok=True)
        build(logo, s).save(p, optimize=True)
    build(logo, 256).save(out / "hx-desk-lyrics.png", optimize=True)
    print(f"icons from {src} -> {out}")


if __name__ == "__main__":
    main()
