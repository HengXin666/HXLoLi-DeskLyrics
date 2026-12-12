#!/usr/bin/env bash
# M2 复现: 3 首歌 x 3 个时刻 + 溯源用合成 ASS, 原生 hxdl-render-frame 与博客 wasm Worker 逐字节比对.
# 用法: m2-verify.sh <hxdl-render-frame 所在构建目录> [输出目录=/tmp/hxdl-m2]
# 依赖: HXLoLi 与 HXLoLi-Music 在 ~/Loli/code/HXLoLis/blog/ 下; playwright-core + google-chrome-stable (见 run.cjs)
set -euo pipefail
BUILD=$(realpath "$1")
O=${2:-/tmp/hxdl-m2}
HERE=$(cd "$(dirname "$0")" && pwd)
R=$(dirname "$HERE")
BLOG=${HXDL_BLOG:-$HOME/Loli/code/HXLoLis/blog/HXLoLi}
M=${HXDL_MUSIC:-$HOME/Loli/code/HXLoLis/blog/HXLoLi-Music}
X=$BUILD/hxdl-render-frame
mkdir -p "$O/fonts" "$O/native" "$O/prov/img"

BRAVELY="$M/static/music/Charlotte/Lia - Bravely You.ass"
LOLI="$M/static/music/ちぃむdmp☆/ちぃむdmp☆ - ろりこんでよかった~.assfx.ass"
KACHOU="$M/static/music/东方/華鳥風月 (花鸟风月) - 幽閉サテライト.ass"

python3 "$R/tools/prepare_fonts.py" "$M/static/info/0fd07f086eeb.json" "$M" "$BLOG" "$O/fonts/bravely" >/dev/null
python3 "$R/tools/prepare_fonts.py" "$M/static/info/cea8f6c4f236.assfx.json" "$M" "$BLOG" "$O/fonts/lolicon" >/dev/null
python3 "$R/tools/prepare_fonts.py" "$M/static/info/5316fd6cd47c.json" "$M" "$BLOG" "$O/fonts/kachou" >/dev/null
# 溯源用: 只有 NotoSansSC + 兜底字体, 贴图借華鳥風月的一张
mkdir -p "$O/fonts/prov" && rm -f "$O/fonts/prov"/* "$O/fonts/prov"/.fallback*
ln -sf "$(readlink "$O/fonts/bravely/NotoSansSC-Regular.ttf")" "$O/fonts/prov/NotoSansSC-Regular.ttf"
ln -sf "$(readlink "$O/fonts/bravely/.fallback-default.woff2")" "$O/fonts/prov/.fallback-default.woff2"
cp "$HERE/provenance.ass" "$O/prov/"
cp "$M/static/music/东方/kachou-art/c_birdA_64.png" "$O/prov/img/tex.png"

"$X" "$O/prov/provenance.ass" "$O/fonts/prov" 0,2500,5000,7500 "$O/native/prov.png"
"$X" "$BRAVELY" "$O/fonts/bravely" 30500,166400,294250 "$O/native/bravely.png"
"$X" "$LOLI" "$O/fonts/lolicon" 59300,156700,183150 "$O/native/lolicon.png"
"$X" "$KACHOU" "$O/fonts/kachou" 34200,161500,175600 "$O/native/kachou.png"

python3 - "$O" "$BRAVELY" "$LOLI" "$KACHOU" <<'EOF'
import json, sys
O, b, l, k = sys.argv[1:5]
cases = [
    {"name": "prov", "ass": f"{O}/prov/provenance.ass", "fontsDir": f"{O}/fonts/prov", "times": [0, 2500, 5000, 7500]},
    {"name": "bravely", "ass": b, "fontsDir": f"{O}/fonts/bravely", "times": [30500, 166400, 294250]},
    {"name": "lolicon", "ass": l, "fontsDir": f"{O}/fonts/lolicon", "times": [59300, 156700, 183150]},
    {"name": "kachou", "ass": k, "fontsDir": f"{O}/fonts/kachou", "times": [34200, 161500, 175600]},
]
for c in cases:
    c["native"] = f"{O}/native/{c['name']}"
json.dump(cases, open(f"{O}/cases.json", "w"), ensure_ascii=False)
EOF
node "$HERE/run.cjs" "$O/cases.json" "$O/cmp" | grep -v '^  console'
