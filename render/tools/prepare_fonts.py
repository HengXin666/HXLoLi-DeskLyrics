#!/usr/bin/env python3
"""按博客 AssLyrics.tsx 的规则为一首歌建字体目录 (等同 Worker 里的 /fonts).

规则 (HXLoLi src/components/MusicPlayer/AssLyrics.tsx):
  - detail.assFontMap 的值 + detail.fonts, 按 /static/... 相对路径去重 (保持顺序)
  - 没有同名 NotoSansSC-Regular.ttf 时追加 /static/music/fonts/NotoSansSC-Regular.ttf
  - 每个写成 /fonts/<文件名> (同名后写覆盖先写)
  - Worker 自带兜底: /fonts/.fallback-default.woff2 (博客 static/music/ass-worker/default.woff2)

用法: prepare_fonts.py <detail.json> <HXLoLi-Music 根> <HXLoLi 根> <输出目录>
输出目录里放符号链接; 打印 JSON 清单 (供对照页用同样的文件).
"""
import json
import os
import sys
from urllib.parse import unquote

detail_path, music_root, blog_root, out_dir = sys.argv[1:5]
detail = json.load(open(detail_path, encoding="utf-8"))
CJK = "/static/music/fonts/NotoSansSC-Regular.ttf"


def to_rel(url: str) -> str:
    i = url.find("/static/")
    if i < 0 or not url.startswith(("http://", "https://")):
        return url
    return unquote(url[i:].split("?")[0])


seen, items = set(), []
for u in list((detail.get("assFontMap") or {}).values()) + list(detail.get("fonts") or []):
    k = to_rel(u)
    if k not in seen:
        seen.add(k)
        items.append(k)
if not any(k.split("/")[-1] == CJK.split("/")[-1] for k in items):
    items.append(CJK)

os.makedirs(out_dir, exist_ok=True)
for f in os.listdir(out_dir):
    os.unlink(os.path.join(out_dir, f))
manifest = []
for rel in items:
    src = os.path.join(music_root, rel.lstrip("/"))
    if not os.path.exists(src):
        raise SystemExit(f"缺字体文件: {src}")
    name = rel.split("/")[-1]
    dst = os.path.join(out_dir, name)
    if os.path.lexists(dst):
        os.unlink(dst)
    os.symlink(os.path.abspath(src), dst)
    manifest.append({"rel": rel, "name": name})
fb = os.path.join(blog_root, "static/music/ass-worker/default.woff2")
os.symlink(os.path.abspath(fb), os.path.join(out_dir, ".fallback-default.woff2"))
print(json.dumps(manifest, ensure_ascii=False))
