from common import *

D = 12
W, H = 960, 500
A = (60, 110, 410, 240)  # screen rects x,y,w,h
B = (490, 110, 410, 240)
BW, BH = 176, 62
pa = (A[0] + 120, A[1] + 150)
pb = (B[0] + 120, B[1] + 150)
# timeline
press1, move1, rel1 = 1.5, 1.9, 4.6
press2, move2, rel2 = 7.5, 7.9, 10.6
s = [
    header(
        W,
        H,
        "拖拽: 每块屏一张透明 layer surface, 歌词框只是画在上面的矩形",
        "拖拽: 每块屏一张透明 surface, 歌词框只是上面的一个矩形",
        "拖动只改全局坐标里的矩形, 不改 margins, 不重建 surface, 也不等合成器往返",
    )
]
s.append(f'<clipPath id="ca"><rect x="{A[0]}" y="{A[1]}" width="{A[2]}" height="{A[3]}"/></clipPath>')
s.append(f'<clipPath id="cb"><rect x="{B[0]}" y="{B[1]}" width="{B[2]}" height="{B[3]}"/></clipPath>')
for (x, y, w, h), name in ((A, "屏 A · 缩放 1.5"), (B, "屏 B · 缩放 1.7")):
    s.append(
        f'<rect x="{x - 8}" y="{y - 8}" width="{w + 16}" height="{h + 16}" rx="10" fill="{PANEL}" stroke="{LINE}" stroke-width="2"/>'
    )
    s.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="url(#wall)"/>')
    # a normal window on the desktop
    s.append(
        f'<rect x="{x + 40}" y="{y + 30}" width="{w - 150}" height="{h - 110}" rx="6" fill="#0f1420" stroke="{LINE}"/>'
    )
    s.append(f'<rect x="{x + 40}" y="{y + 30}" width="{w - 150}" height="18" rx="6" fill="#1f2633"/>')
    for i in range(4):
        s.append(
            f'<rect x="{x + 56}" y="{y + 62 + i * 16}" width="{(w - 200) * (0.9 - i * 0.17):.0f}" height="6" rx="3" fill="{DIM}" fill-opacity=".35"/>'
        )
    s.append(f'<path d="M{x + w / 2 - 30} {y + h + 8} h60 l12 26 h-84 z" fill="{PANEL}" stroke="{LINE}"/>')
    s.append(f'<text x="{x + w / 2}" y="{y + h + 56}" font-size="15" fill="{TXT}" text-anchor="middle">{name}</text>')


def surface(rect, mapped_kf):
    x, y, w, h = rect
    g = [f'<g opacity="1">{anim("opacity", mapped_kf, D)}']
    g.append(
        f'<rect x="{x + 5}" y="{y + 5}" width="{w - 10}" height="{h - 10}" rx="4" fill="{BLUE}" fill-opacity=".05" stroke="{BLUE}" stroke-width="2" stroke-dasharray="7 5"/>'
    )
    g.append(
        f'<text x="{x + 14}" y="{y + 24}" font-size="13" fill="{BLUE}" font-family="{MONO}">layer surface · 已映射</text>'
    )
    g.append("</g>")
    return "\n".join(g)


def fade(on_at, off_at, start_on):
    # opacity keyframes: on (1) / off (0) with .35s fades
    kf = [(0, 1 if start_on else 0)]
    for t, v in sorted([(on_at, 1), (off_at, 0)] if start_on is False else [(off_at, 0), (on_at, 1)]):
        prev = kf[-1][1]
        kf += [(t, prev), (t + 0.35, v)]
    return kf


# A: mapped at start, unmapped after rel1, mapped again at press2
sa = [(0, 1), (rel1, 1), (rel1 + 0.4, 0.12), (press2, 0.12), (press2 + 0.35, 1)]
# B: unmapped, mapped at press1, stays (home) until rel2 then unmapped
sb = [(0, 0.12), (press1, 0.12), (press1 + 0.35, 1), (rel2, 1), (rel2 + 0.4, 0.12)]
s.append(surface(A, sa))
s.append(surface(B, sb))
for rect, kf in ((A, sa), (B, sb)):
    x, y, w, h = rect
    inv = [(t, round(1 - (v - 0.12) / 0.88, 2)) for t, v in kf]
    s.append(
        f'<text x="{x + 14}" y="{y + 24}" font-size="13" fill="{DIM}" font-family="{MONO}" opacity="0">layer surface · 未映射{anim("opacity", inv, D)}</text>'
    )

# home badge
hk = [(0, 1), (rel1, 1), (rel1 + 0.3, 0), (rel2, 0), (rel2 + 0.3, 1)]
for rect, kf in ((A, hk), (B, [(t, 1 - v) for t, v in hk])):
    x, y, w, h = rect
    s.append(
        f'<g opacity="0">{anim("opacity", kf, D)}<rect x="{x + w - 70}" y="{y + 10}" width="58" height="24" rx="12" fill="{PINK}"/>'
        f'<text x="{x + w - 41}" y="{y + 27}" font-size="13" font-weight="700" fill="#2a0a2a" text-anchor="middle">主屏</text></g>'
    )

# box: moving group defined once, drawn twice with per-screen clip
mv = [(0, pa), (move1, pa), (rel1, pb), (move2, pb), (rel2, pa)]
s.append(
    f'<defs><g id="box">{anim("transform", mv, D, transform="translate")}{lyrics_box(BW, BH, line1="星の光を 追いかけて")}</g></defs>'
)
s.append(f'<use href="#box" clip-path="url(#ca)"/>')
s.append(f'<use href="#box" clip-path="url(#cb)"/>')

# cursor + press ring
cur = [(t, (p[0] + 20, p[1] + 14)) for t, p in mv]
ring = [
    (0, 0),
    (press1, 0),
    (press1 + 0.1, 0.9),
    (rel1, 0.9),
    (rel1 + 0.2, 0),
    (press2, 0),
    (press2 + 0.1, 0.9),
    (rel2, 0.9),
    (rel2 + 0.2, 0),
]
s.append(
    f"<g>{anim('transform', cur, D, transform='translate')}"
    f'<circle r="13" fill="none" stroke="{PINK}" stroke-width="2.5" opacity="0">{anim("opacity", ring, D)}</circle>{CURSOR}</g>'
)

# step cards
cards = [
    ("① 按下", "所有屏的 surface 先映射", [(press1, press1 + 1.2), (press2, press2 + 1.2)]),
    ("② 拖动", "只改矩形, 重画脏区, 零往返", [(move1, rel1), (move2, rel2)]),
    ("③ 松手", "中心所在屏成为主屏, 写盘", [(rel1, press2), (rel2, D)]),
]
cw, gap, cy = 280, 20, 426
for i, (t1, t2, spans) in enumerate(cards):
    x = 36 + i * (cw + gap)
    on = lambda t: any(a <= t < b for a, b in spans) or (spans[-1][1] == D and t < press1)
    edges = sorted(
        {0} | {a for a, _ in spans} | {b for _, b in spans if b < D} | ({press1} if spans[-1][1] == D else set())
    )
    kf = [(t, 1 if on(t) else 0) for t in edges]
    s.append(
        f'<rect x="{x}" y="{cy}" width="{cw}" height="56" rx="12" fill="{PANEL}" stroke="{LINE}" stroke-width="1.5"/>'
    )
    s.append(
        f'<rect x="{x}" y="{cy}" width="{cw}" height="56" rx="12" fill="{PINK}" fill-opacity=".08" stroke="{PINK}" stroke-width="2" opacity="0">{anim("opacity", kf, D, discrete=True)}</rect>'
    )
    s.append(f'<text x="{x + 16}" y="{cy + 23}" font-size="15" font-weight="700" fill="{PINK}">{t1}</text>')
    s.append(f'<text x="{x + 16}" y="{cy + 45}" font-size="14" fill="{TXT}">{t2}</text>')
s.append(FOOTER)
open(OUT / "drag.svg", "w").write("\n".join(s))
