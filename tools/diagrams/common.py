# 生成 docs/images 下的动态图解; 用法: python3 tools/diagrams/<名字>.py
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / "docs" / "images"
FONT = "-apple-system,BlinkMacSystemFont,'Segoe UI','Noto Sans',Helvetica,Arial,'PingFang SC','Hiragino Sans','Microsoft YaHei','Noto Sans CJK SC','WenQuanYi Micro Hei',sans-serif"
MONO = "ui-monospace,SFMono-Regular,'SF Mono',Menlo,Consolas,'Liberation Mono',monospace"
PINK, BLUE, PURPLE = "#ff88ff", "#58c4ff", "#bc8cff"
BG, PANEL, LINE, TXT, DIM = "#0d1117", "#161b22", "#30363d", "#c9d1d9", "#8b949e"
EASE = ".42 0 .58 1"


def _fmt(v):
    if isinstance(v, (int, float)):
        return f"{v:g}"
    if isinstance(v, tuple):
        return " ".join(_fmt(x) for x in v)
    return str(v)


def anim(attr, kf, dur, discrete=False, transform=None):
    """kf: [(t, value)], t in seconds, first 0 and last dur added if missing"""
    if kf[0][0] != 0:
        kf = [(0, kf[0][1])] + kf
    if kf[-1][0] != dur:
        kf = kf + [(dur, kf[-1][1])]
    kt = ";".join(f"{t / dur:.4f}".rstrip("0").rstrip(".") or "0" for t, _ in kf)
    vals = ";".join(_fmt(v) for _, v in kf)
    tag = "animateTransform" if transform else "animate"
    extra = f' type="{transform}"' if transform else ""
    if discrete:
        mode = 'calcMode="discrete"'
    else:
        mode = 'calcMode="spline" keySplines="' + ";".join([EASE] * (len(kf) - 1)) + '"'
    return (
        f'<{tag} attributeName="{attr}"{extra} dur="{dur}s" repeatCount="indefinite" '
        f'keyTimes="{kt}" values="{vals}" {mode}/>'
    )


def header(w, h, label, title, subtitle):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="{label}">
<defs>
  <linearGradient id="hg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{PINK}"/><stop offset="1" stop-color="{PURPLE}"/></linearGradient>
  <linearGradient id="wall" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#1b2140"/><stop offset="1" stop-color="#2a1633"/></linearGradient>
  <pattern id="hatch" width="8" height="8" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><rect width="8" height="8" fill="{BLUE}" fill-opacity=".10"/><line x1="0" y1="0" x2="0" y2="8" stroke="{BLUE}" stroke-opacity=".55" stroke-width="2"/></pattern>
</defs>
<rect x="1" y="1" width="{w - 2}" height="{h - 2}" rx="24" fill="{BG}" stroke="{LINE}" stroke-width="2"/>
<g font-family="{FONT}">
<text x="36" y="50" font-size="22" font-weight="700" fill="url(#hg)">{title}</text>
<text x="36" y="78" font-size="15" fill="{DIM}">{subtitle}</text>
'''


FOOTER = "</g>\n</svg>\n"

CURSOR = (
    '<path d="M0 0 L0 20 L5.5 15 L9.5 24 L13 22.5 L9 14 L16 14 Z" fill="#fff" stroke="#0d1117" '
    'stroke-width="1.5" stroke-linejoin="round"/>'
)


def lyrics_box(w, h, bg=True, bar=True, line1="星の光を 追いかけて", line2="", fs=15):
    """lyrics box drawn at origin"""
    out = []
    if bg:
        out.append(
            f'<rect width="{w}" height="{h}" rx="8" fill="#000" fill-opacity=".45" stroke="{PINK}" stroke-opacity=".7" stroke-width="1.5"/>'
        )
    if bar:
        n = 7
        gap = 13
        x0 = w / 2 - (n - 1) * gap / 2
        for i in range(n):
            out.append(f'<circle cx="{x0 + i * gap:g}" cy="11" r="3.2" fill="#ff13ff" fill-opacity=".85"/>')
    y = 24 + (h - 24) / 2 + (0 if line2 else fs * 0.35)
    if line2:
        y -= fs * 0.3
    out.append(
        f'<text x="{w / 2:g}" y="{y:g}" font-size="{fs}" font-weight="700" text-anchor="middle" fill="{PINK}" stroke="#2a0a2a" stroke-width="3" paint-order="stroke">{line1}</text>'
    )
    if line2:
        out.append(
            f'<text x="{w / 2:g}" y="{y + fs * 1.3:g}" font-size="{fs - 3}" text-anchor="middle" fill="{BLUE}" stroke="#08202c" stroke-width="3" paint-order="stroke">{line2}</text>'
        )
    return "\n".join(out)
