#!/usr/bin/env python3
"""把写作窗口的网页与它用到的 npm 依赖放进一个目录 (运行时离线加载), 预览的渲染进程 (src/write/node) 放进 node/

用法: tools/stage-write-web.py <src/write/web> <node_modules> <输出目录>
Monaco 只留编辑器本体, 基础语言高亮与中文界面; 去掉 TS/CSS/HTML/JSON 语言服务与 source map
"""
import shutil
import sys
from pathlib import Path

FILES = {
    "qwebchannel/qwebchannel.js": "qwebchannel.js",
}
MONACO_DROP_LANG = {"typescript", "css", "html", "json"}


def monaco_keep(rel: Path) -> bool:
    if rel.suffix == ".map":
        return False
    if rel.name.startswith("nls.messages.") and rel.name != "nls.messages.zh-cn.js":
        return False
    return not (len(rel.parts) > 1 and rel.parts[0] == "language" and rel.parts[1] in MONACO_DROP_LANG)


def main() -> None:
    src, mods, out = (Path(a) for a in sys.argv[1:4])
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    for f in src.iterdir():
        if f.is_file() and f.suffix in {".html", ".js", ".css", ".svg"}:
            shutil.copy2(f, out / f.name)
    vendor = out / "vendor"
    for s, d in FILES.items():
        (vendor / d).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(mods / s, vendor / d)
    shutil.copytree(src.parent / "node", out / "node")
    mon = mods / "monaco-editor/min/vs"
    for f in mon.rglob("*"):
        rel = f.relative_to(mon)
        if f.is_file() and monaco_keep(rel):
            dst = vendor / "monaco/vs" / rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(f, dst)
    size = sum(f.stat().st_size for f in out.rglob("*") if f.is_file())
    print(f"write web: {size / 1e6:.1f} MB -> {out}")


if __name__ == "__main__":
    main()
