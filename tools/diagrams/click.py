from common import *

D = 10
W, H = 960, 500
s = [
    header(
        W,
        H,
        "点击穿透: Wayland 输入区域",
        "穿透: 输入区域 (input region) 决定哪些像素收鼠标",
        "画面上看得见的不一定收输入; 不在输入区里的点击, 合成器直接交给下面的窗口",
    )
]
PW, PH, PY = 430, 270, 134
LOCK = 92  # lock button x inside box (bar)


def panel(px, locked):
    o = []
    title = "锁定: 输入区只剩锁按钮" if locked else "解锁: 输入区 = 歌词框"
    o.append(
        f'<text x="{px}" y="{PY - 8}" font-size="16" font-weight="700" fill="{BLUE if locked else PINK}">{title}</text>'
    )
    o.append(
        f'<rect x="{px}" y="{PY + 4}" width="{PW}" height="{PH}" rx="12" fill="url(#wall)" stroke="{LINE}" stroke-width="2"/>'
    )
    # normal window below
    wx, wy = px + 30, PY + 30
    o.append(f'<rect x="{wx}" y="{wy}" width="300" height="170" rx="8" fill="#0f1420" stroke="{LINE}"/>')
    o.append(f'<rect x="{wx}" y="{wy}" width="300" height="22" rx="8" fill="#1f2633"/>')
    o.append(f'<text x="{wx + 12}" y="{wy + 16}" font-size="12" fill="{DIM}">下面的普通窗口</text>')
    for i in range(6):
        o.append(
            f'<rect x="{wx + 16}" y="{wy + 40 + i * 18}" width="{240 - (i * 37) % 120}" height="6" rx="3" fill="{DIM}" fill-opacity=".35"/>'
        )
    bx, by, bw, bh = px + 120, PY + 128, 220, 74
    # input region
    if locked:
        o.append(
            f'<rect x="{bx + LOCK - 3}" y="{by}" width="30" height="30" fill="url(#hatch)" stroke="{BLUE}" stroke-width="1.5"/>'
        )
    else:
        o.append(f'<rect x="{bx}" y="{by}" width="{bw}" height="{bh}" rx="8" fill="url(#hatch)"/>')
    o.append(f'<g transform="translate({bx} {by})">')
    if locked:
        o.append(lyrics_box(bw, bh, bg=False, bar=False, line1="星の光を 追いかけて", fs=17))
        # lock icon appears on hover
        hov = [(0, 0), (5.2, 0), (5.5, 1), (8.6, 1), (9, 0)]
        o.append(
            f'<g opacity="0">{anim("opacity", hov, D)}<rect x="{LOCK + 3}" y="13" width="18" height="13" rx="2.5" fill="#ff13ff"/>'
            f'<path d="M{LOCK + 7} 13 v-4 a5 5 0 0 1 10 0 v4" fill="none" stroke="#ff13ff" stroke-width="2.4"/></g>'
        )
    else:
        o.append(lyrics_box(bw, bh, line1="星の光を 追いかけて", fs=17))
    o.append("</g>")
    # labels
    o.append(
        f'<text x="{px + 10}" y="{PY + PH + 34}" font-size="14" fill="{TXT}" font-family="{MONO}">set_input_region({"锁按钮 30×30" if locked else "歌词框"})</text>'
    )
    o.append(
        f'<text x="{px + 10}" y="{PY + PH + 58}" font-size="14" fill="{DIM}">{"歌词本身也穿透; 锁按钮平时隐形, 悬停才显示" if locked else "框内可拖动, 拖边缩放, 点控制条; 框外穿透"}</text>'
    )
    # cursor
    c1 = (bx + 168, by + 52)  # on lyrics text
    c0 = (bx + 250, by - 60)
    if locked:
        c2 = (bx + LOCK + 12, by + 16)
        path = [(0, c0), (1, c0), (2.2, c1), (4.4, c1), (5.3, c2), (8.8, c2), (9.6, c0)]
        r1 = (c1, [(0, 0), (2.4, 0), (2.5, 1), (3.6, 0)], BLUE)
        r2 = (c2, [(0, 0), (6.2, 0), (6.3, 1), (7.4, 0)], PINK)
        tips = [
            ("穿透到下面的窗口", c1, BLUE, [(0, 0), (2.5, 0), (2.8, 1), (4.3, 1), (4.6, 0)]),
            ("只有锁按钮收输入, 点一下解锁", c2, PINK, [(0, 0), (6.3, 0), (6.6, 1), (8.4, 1), (8.7, 0)]),
        ]
    else:
        drag = (c1[0] + 40, c1[1])
        path = [(0, c0), (1, c0), (2.2, c1), (3, c1), (4.4, drag), (5.4, drag), (6.8, c1), (8.8, c1), (9.6, c0)]
        r1 = (c1, [(0, 0), (2.4, 0), (2.5, 1), (3.6, 0)], PINK)
        r2 = None
        tips = [("框收到点击, 可以拖动", c1, PINK, [(0, 0), (2.5, 0), (2.8, 1), (6.6, 1), (6.9, 0)])]
        # box nudges with the drag
        mv = [(0, (0, 0)), (3, (0, 0)), (4.4, (40, 0)), (5.4, (40, 0)), (6.8, (0, 0))]
        o = [
            x.replace(
                f'<g transform="translate({bx} {by})">',
                f'<g><g>{anim("transform", mv, D, transform="translate")}<g transform="translate({bx} {by})">',
            )
            for x in o
        ]
        i = o.index("</g>", [k for k, x in enumerate(o) if x.startswith("<g><g>")][0])
        o[i] = "</g></g></g>"
        hatch_i = [k for k, x in enumerate(o) if "url(#hatch)" in x][0]
        o[hatch_i] = f"<g>{anim('transform', mv, D, transform='translate')}{o[hatch_i]}</g>"
    for (cx, cy), kf, col in [r for r in (r1, r2) if r]:
        o.append(
            f'<circle cx="{cx}" cy="{cy}" r="16" fill="none" stroke="{col}" stroke-width="3" opacity="0">{anim("opacity", kf, D)}</circle>'
        )
    for text, (cx, cy), col, kf in tips:
        tw = len(text) * 14 + 24
        tx = min(cx - 20, px + PW - tw - 8)
        o.append(
            f'<g opacity="0">{anim("opacity", kf, D)}<rect x="{tx}" y="{cy - 64}" width="{tw}" height="28" rx="14" fill="{PANEL}" stroke="{col}" stroke-width="1.5"/>'
            f'<text x="{tx + 12}" y="{cy - 45}" font-size="14" fill="{col}">{text}</text></g>'
        )
    o.append(f"<g>{anim('transform', path, D, transform='translate')}{CURSOR}</g>")
    return "\n".join(o)


s.append(panel(36, False))
s.append(panel(494, True))
s.append(FOOTER)
open(OUT / "click.svg", "w").write("\n".join(s))
