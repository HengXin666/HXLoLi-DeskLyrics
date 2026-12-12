from common import *

D = 12
W, H = 960, 520
s = [
    header(
        W,
        H,
        "记忆显示器: 按 EDID 认屏",
        "记忆显示器: 认的是显示器本身, 不是接口名",
        '位置存成 "哪块屏 (EDID) + 屏内坐标"; 那块屏不在就收起, 插回来 (换了接口也行) 自动出现',
    )
]
# other monitor
O = (40, 160, 190, 118)
X = (272, 150, 250, 156)


def mon(r, label, sub):
    x, y, w, h = r
    return (
        f'<rect x="{x - 7}" y="{y - 7}" width="{w + 14}" height="{h + 14}" rx="9" fill="{PANEL}" stroke="{LINE}" stroke-width="2"/>'
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="url(#wall)"/>'
        f'<path d="M{x + w / 2 - 22} {y + h + 7} h44 l9 18 h-62 z" fill="{PANEL}" stroke="{LINE}"/>'
        f'<text x="{x - 6}" y="{y - 20}" font-size="14" fill="{TXT}">{label}</text>'
        f'<text x="{x + w + 6}" y="{y - 20}" font-size="12" fill="{DIM}" text-anchor="end" font-family="{MONO}">{sub}</text>'
    )


s.append(mon(O, "另一块屏", "DP-1"))
s.append(mon(X, "钉住的显示器", "EDID a1f3…"))
# screen X power: dim overlay when unplugged
off = [(0, 0), (2.6, 0), (2.9, 0.78), (5.2, 0.78), (5.6, 0)]
s.append(
    f'<rect x="{X[0]}" y="{X[1]}" width="{X[2]}" height="{X[3]}" fill="#05070a" opacity="0">{anim("opacity", off, D)}</rect>'
)
# lyrics box on X at in-screen (50, 92)
bx, by = X[0] + 40, X[1] + 92
show = [(0, 1), (2.5, 1), (2.7, 0), (7.6, 0), (8, 1)]
s.append(
    f'<g opacity="1">{anim("opacity", show, D)}<g transform="translate({bx} {by})">{lyrics_box(170, 50, bg=False, bar=False, line1="星の光を 追いかけて", fs=15)}</g>'
    f'<text x="{X[0] + 8}" y="{X[1] + 18}" font-size="12" fill="{BLUE}" font-family="{MONO}">屏内 (40, 92)</text></g>'
)
# host with ports
hx, hy = 150, 420
s.append(f'<rect x="{hx}" y="{hy}" width="300" height="56" rx="10" fill="{PANEL}" stroke="{LINE}" stroke-width="2"/>')
s.append(f'<text x="{hx + 16}" y="{hy + 34}" font-size="14" fill="{TXT}">主机</text>')
ports = {"DP-1": hx + 92, "HDMI-A-1": hx + 168, "HDMI-A-3": hx + 244}
for name, px in ports.items():
    s.append(f'<rect x="{px - 14}" y="{hy + 10}" width="28" height="12" rx="3" fill="#0b0f15" stroke="{DIM}"/>')
    s.append(
        f'<text x="{px}" y="{hy + 42}" font-size="11" fill="{DIM}" text-anchor="middle" font-family="{MONO}">{name}</text>'
    )


def cable(px, tx, kf, col):
    return (
        f'<path d="M{px} {hy + 10} C{px} {hy - 40}, {tx} {hy - 60}, {tx} {X[1] + X[3] + 24}" fill="none" stroke="{col}" stroke-width="3" opacity="0">'
        f"{anim('opacity', kf, D)}</path>"
    )


s.append(
    f'<path d="M{ports["DP-1"]} {hy + 10} C{ports["DP-1"]} {hy - 50}, {O[0] + O[2] / 2} {hy - 70}, {O[0] + O[2] / 2} {O[1] + O[3] + 24}" fill="none" stroke="{DIM}" stroke-width="3"/>'
)
s.append(cable(ports["HDMI-A-3"], X[0] + X[2] / 2 + 8, [(0, 1), (2.5, 1), (2.6, 0)], PINK))
s.append(cable(ports["HDMI-A-1"], X[0] + X[2] / 2 - 8, [(0, 0), (5.0, 0), (5.1, 1)], PINK))
# score table
tx, ty = 560, 108
rows = [
    ("EDID 相同, 接口相同", "100"),
    ("EDID 相同, 换了接口", "90"),
    ("无 EDID, 型号唯一, 接口相同", "80"),
    ("无 EDID, 型号与接口都相同", "75"),
    ("型号全场唯一 (换了同款显示器)", "70"),
    ("只有接口名相同", "40 ✗"),
]
s.append(f'<rect x="{tx}" y="{ty}" width="364" height="{len(rows) * 34 + 50}" rx="14" fill="{PANEL}" stroke="{LINE}"/>')
s.append(
    f'<text x="{tx + 18}" y="{ty + 28}" font-size="15" font-weight="700" fill="{TXT}">每块屏打分, 取最高, ≥ 60 才认</text>'
)
for i, (k, v) in enumerate(rows):
    y = ty + 44 + i * 34
    if i == 1:
        hl = [(0, 0), (6.0, 0), (6.3, 1), (11.4, 1), (11.8, 0)]
        s.append(
            f'<rect x="{tx + 8}" y="{y}" width="348" height="30" rx="8" fill="{PINK}" fill-opacity=".14" stroke="{PINK}" stroke-width="1.5" opacity="0">{anim("opacity", hl, D)}</rect>'
        )
    s.append(f'<text x="{tx + 20}" y="{y + 20}" font-size="14" fill="{TXT}">{k}</text>')
    s.append(
        f'<text x="{tx + 342}" y="{y + 20}" font-size="14" font-weight="700" fill="{PINK if i < 5 else DIM}" text-anchor="end" font-family="{MONO}">{v}</text>'
    )
# event log
ly = ty + len(rows) * 34 + 70
s.append(f'<rect x="{tx}" y="{ly}" width="364" height="112" rx="14" fill="#0b0f15" stroke="{LINE}"/>')
events = [
    ((0, 2.6), "启动: 找到 a1f3… (HDMI-A-3)", "放到屏内 (40, 92)"),
    ((2.6, 5.0), "screenRemoved: 那块屏不在了", "收起浮窗, 不跳到 DP-1, 不改配置"),
    ((5.0, 7.8), "screenAdded: HDMI-A-1 打分", "EDID 相同, 换了接口 → 90"),
    ((7.8, 12), "回到这块屏, 还是屏内 (40, 92)", "配置里的位置一个像素都没变"),
]
for (a, b), l1, l2 in events:
    kf = [(0, 1 if a == 0 else 0), (a, 1 if a == 0 else 0), (a + 0.25, 1), (b - 0.2, 1), (b, 0 if b < D else 1)]
    if a == 0:
        kf = [(0, 1), (b - 0.2, 1), (b, 0)]
    if b == D:
        kf = [(0, 0), (a, 0), (a + 0.25, 1), (D - 0.25, 1), (D, 0)]
    s.append(
        f'<g opacity="0">{anim("opacity", kf, D)}<text x="{tx + 18}" y="{ly + 34}" font-size="13" fill="{BLUE}" font-family="{MONO}">[ctl]</text>'
        f'<text x="{tx + 18}" y="{ly + 62}" font-size="15" fill="{TXT}">{l1}</text>'
        f'<text x="{tx + 18}" y="{ly + 88}" font-size="14" fill="{DIM}">{l2}</text></g>'
    )
s.append(FOOTER)
open(OUT / "edid.svg", "w").write("\n".join(s))
