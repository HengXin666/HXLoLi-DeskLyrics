from common import *

D = 10
W, H = 960, 500
s = [
    header(
        W,
        H,
        "透明置顶: wlr-layer-shell 的四层",
        "置顶: 不是普通窗口, 而是 layer-shell 的一层",
        "合成器按层叠放: 壁纸 → Bottom → 普通窗口 → Top → Overlay; 歌词 surface 自己选层, 自己选屏",
    )
]
PW_, PH_ = 220, 130
M = "matrix(.86 .4 -.86 .4 {x} {y})"
cx, base, step = 240, 460, 52
planes = [
    ("Background", "壁纸", 0),
    ("Bottom", "", 1),
    ("普通窗口", "xdg_toplevel", 2),
    ("Top", "", 3),
    ("Overlay", "", 4),
]


def ypos(i):
    return base - i * step - (PH_ + PW_) * 0.4


def plane(i, kind):
    x, y = cx, ypos(i)
    t = M.format(x=x, y=y)
    o = [f'<g transform="{t}">']
    if kind == "wall":
        o.append(f'<rect width="{PW_}" height="{PH_}" rx="6" fill="url(#wall)" stroke="{LINE}" stroke-width="1.5"/>')
    elif kind == "win":
        o.append(
            f'<rect width="{PW_}" height="{PH_}" rx="6" fill="{DIM}" fill-opacity=".04" stroke="{LINE}" stroke-dasharray="5 4"/>'
        )
        o.append(
            f'<rect x="16" y="14" width="130" height="86" rx="5" fill="#0f1420" stroke="{DIM}" stroke-opacity=".6"/>'
        )
        o.append(f'<rect x="16" y="14" width="130" height="12" rx="5" fill="#1f2633"/>')
        o.append(
            f'<rect x="96" y="50" width="108" height="66" rx="5" fill="#141a26" stroke="{DIM}" stroke-opacity=".6"/>'
        )
        o.append(f'<rect x="96" y="50" width="108" height="12" rx="5" fill="#1f2633"/>')
    else:
        o.append(
            f'<rect width="{PW_}" height="{PH_}" rx="6" fill="{DIM}" fill-opacity=".03" stroke="{LINE}" stroke-dasharray="5 4"/>'
        )
    o.append("</g>")
    return "\n".join(o)


s.append(plane(0, "wall"))
s.append(plane(1, "empty"))
s.append(plane(2, "win"))
s.append(plane(3, "empty"))
s.append(plane(4, "empty"))
# lyrics surface: moves between Top (3) and Overlay (4)
up = ypos(4) - ypos(3)
mv = [(0, (0, 0)), (4, (0, 0)), (5, (0, up)), (8.5, (0, up)), (9.5, (0, 0))]
ls = [f'<g>{anim("transform", mv, D, transform="translate")}<g transform="{M.format(x=cx, y=ypos(3))}">']
ls.append(
    f'<rect width="{PW_}" height="{PH_}" rx="6" fill="{BLUE}" fill-opacity=".07" stroke="{BLUE}" stroke-width="2" stroke-dasharray="7 5"/>'
)
ls.append(
    f'<rect x="50" y="80" width="130" height="32" rx="5" fill="#000" fill-opacity=".35" stroke="{PINK}" stroke-width="2"/>'
)
ls.append(
    f'<rect x="64" y="90" width="60" height="5" rx="2.5" fill="{PINK}"/><rect x="64" y="99" width="96" height="5" rx="2.5" fill="{PINK}" fill-opacity=".6"/>'
)
ls.append("</g></g>")
s.append("\n".join(ls))
# labels on the left of each plane
for i, (name, sub, _) in enumerate(planes):
    y = ypos(i) + 56
    s.append(
        f'<text x="{cx - 124}" y="{y}" font-size="14" font-weight="700" fill="{TXT}" text-anchor="end">{name}</text>'
    )
    if sub:
        s.append(
            f'<text x="{cx - 124}" y="{y + 18}" font-size="12" fill="{DIM}" text-anchor="end" font-family="{MONO}">{sub}</text>'
        )
# lyrics tag following the surface
tagx = cx + 206
tag = [f"<g>{anim('transform', mv, D, transform='translate')}"]
tag.append(
    f'<line x1="{cx + 120}" y1="{ypos(3) + 60}" x2="{tagx - 6}" y2="{ypos(3) + 39}" stroke="{PINK}" stroke-width="1.5"/>'
)
tag.append(
    f'<rect x="{tagx - 6}" y="{ypos(3) + 24}" width="128" height="30" rx="15" fill="{PANEL}" stroke="{PINK}" stroke-width="1.5"/>'
)
tag.append(
    f'<text x="{tagx + 58}" y="{ypos(3) + 44}" font-size="14" font-weight="700" fill="{PINK}" text-anchor="middle">歌词 surface</text></g>'
)
s.append("\n".join(tag))
# right: property list
rx, ry = 600, 118
props = [
    ("setLayer(LayerTop)", "在普通窗口之上 (默认)"),
    ("setLayer(LayerOverlay)", "连全屏视频, 游戏也盖住 (设置里可选)"),
    ("setAnchors(上下左右)", "铺满整块屏, 不受窗口管理器摆放"),
    ("setExclusiveZone(-1)", "不挤开面板, 也不被面板挤动"),
    ("KeyboardInteractivityNone", "不抢键盘焦点, 打字不受影响"),
    ("ARGB, 8 位 alpha", "没画的像素全透明"),
    ("不是 xdg_toplevel", "没有标题栏, 天生无边框"),
]
s.append(
    f'<rect x="{rx - 18}" y="{ry - 26}" width="{W - rx - 18}" height="{len(props) * 50 + 20}" rx="14" fill="{PANEL}" stroke="{LINE}"/>'
)
for i, (k, v) in enumerate(props):
    y = ry + i * 50
    hl = ""
    if i in (0, 1):
        on = (
            [(0, 1), (4.5, 1), (4.8, 0.35), (9, 0.35), (9.3, 1)]
            if i == 0
            else [(0, 0.35), (4.5, 0.35), (4.8, 1), (9, 1), (9.3, 0.35)]
        )
        hl = anim("opacity", on, D)
    s.append(
        f'<g>{hl}<text x="{rx}" y="{y}" font-size="14" fill="{BLUE}" font-family="{MONO}">{k}</text>'
        f'<text x="{rx}" y="{y + 21}" font-size="14" fill="{TXT}">{v}</text></g>'
    )
s.append(FOOTER)
open(OUT / "layers.svg", "w").write("\n".join(s))
