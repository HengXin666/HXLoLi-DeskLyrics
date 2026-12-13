#!/usr/bin/env python3
"""快速预览与博客线上页面逐篇对比截图: 同一宽度下截两边的 <article>, 拼成左右并排图并算像素差

用法: tools/preview-parity.py <构建出的 write 目录> <博客仓库> <输出目录> <文章相对仓库路径>...
例: tools/preview-parity.py build/share/hxloli-studio/write ../HXLoLi /tmp/parity blog/2025/05/07/001-小灶分享.md
线上地址取 write.json 默认的 https://km.woa.qzz.io, 可用 HXSS_LIVE 改; 宽度 HXSS_WIDTH (默认 860)
需要 python 的 playwright, 系统的 chromium (或 HXSS_CHROME 指定) 与 ImageMagick
"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.parse
from pathlib import Path

from playwright.sync_api import sync_playwright

LIVE = os.environ.get("HXSS_LIVE", "https://km.woa.qzz.io").rstrip("/")
WIDTH = int(os.environ.get("HXSS_WIDTH", "860"))


def render_all(web: Path, repo: Path, rels: list[str]) -> tuple[list[str], dict[str, dict]]:
    """起一次渲染进程, 逐篇要 HTML; 返回样式表与每篇的结果"""
    cache = Path(tempfile.gettempdir()) / "hxss-parity-css"
    proc = subprocess.Popen(
        ["node", str(web / "node/render.mjs"), str(repo), LIVE, str(cache)],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
    )
    css: list[str] = []
    out: dict[str, dict] = {}
    todo = list(rels)
    fetched = False  # 第二条 css (或 cssError) 是线上样式表下载的结果
    seen_css = 0
    for line in proc.stdout:
        m = json.loads(line)
        if m["type"] == "css":
            css = m["css"]
            seen_css += 1
            fetched = seen_css > 1
        elif m["type"] == "cssError":
            print("取线上样式表失败:", m["error"])
            fetched = True
        elif m["type"] == "fatal":
            sys.exit(m["error"])
        elif m["type"] in ("html", "error"):
            out[m["rel"]] = m
            print(f"{m['rel']}: {m['type']} {m.get('ms', '')} ms {m.get('error', '')}")
        if m["type"] in ("ready", "html", "error") and todo:
            rel = todo.pop(0)
            proc.stdin.write(json.dumps({"id": len(out) + 1, "rel": rel, "text": (repo / rel).read_text()}) + "\n")
            proc.stdin.flush()
        if not todo and len(out) == len(rels) and fetched:
            break
    proc.stdin.close()
    proc.wait()
    return css, out


def live_url(repo: Path, rel: str) -> str:
    text = (repo / rel).read_text()
    slug = re.search(r"^slug:\s*(.+)$", text, re.M)
    if slug:
        path = slug.group(1).strip()
    else:
        p = Path(rel).with_suffix("")
        path = "/" + str(p)
    return LIVE + urllib.parse.quote(path)


def main() -> None:
    web, repo, outdir = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(sys.argv[3])
    rels = sys.argv[4:]
    outdir.mkdir(parents=True, exist_ok=True)
    css, results = render_all(web, repo, rels)
    host = outdir / "host.html"
    host.write_text(
        f'<!doctype html><body style="margin:0;background:#121212"><iframe id="f" src="{(web / "preview.html").as_uri()}" '
        f'style="border:0;width:{WIDTH}px;height:900px"></iframe></body>'
    )
    with sync_playwright() as pw:
        chrome = os.environ.get("HXSS_CHROME") or shutil.which("chromium") or shutil.which("google-chrome-stable")
        browser = pw.chromium.launch(executable_path=chrome, args=["--allow-file-access-from-files"])
        for rel in rels:
            name = Path(rel).stem
            r = results.get(rel, {})
            if "html" not in r:
                continue
            page = browser.new_page(viewport={"width": WIDTH, "height": 900}, color_scheme="dark")
            page.goto(host.as_uri())
            frame = page.frame_locator("#f")
            page.wait_for_timeout(300)
            page.evaluate(
                """([css, html, base]) => { const w = document.getElementById('f').contentWindow;
                w.postMessage({ type: 'css', css }, '*'); w.postMessage({ type: 'html', html, base }, '*'); }""",
                [css, r["html"], (repo / rel).parent.as_uri() + "/"],
            )
            page.wait_for_timeout(1500)
            # iframe 只画可见部分: 拉到整页高度再截
            tall = page.evaluate("() => document.getElementById('f').contentDocument.documentElement.scrollHeight")
            page.set_viewport_size({"width": WIDTH, "height": tall})
            page.evaluate(f"() => {{ document.getElementById('f').style.height = '{tall}px'; }}")
            page.wait_for_timeout(1500)
            if os.environ.get("HXSS_DEBUG"):
                print(page.evaluate("""() => [...document.getElementById('f').contentDocument.querySelectorAll('button[data-hx-wrap]')]
                    .filter((b) => !b.hidden).map((b) => b.closest('div').parentElement.querySelector('pre').scrollWidth + '/' + b.closest('div').parentElement.querySelector('pre').clientWidth)"""))
            frame.locator("article").screenshot(path=str(outdir / f"{name}-studio.png"))
            page.close()
            page = browser.new_page(viewport={"width": WIDTH, "height": 900}, color_scheme="dark")
            page.goto(live_url(repo, rel), wait_until="load", timeout=60000)
            page.wait_for_timeout(5000)
            page.locator("article").first.screenshot(path=str(outdir / f"{name}-blog.png"))
            page.close()
            a, b = outdir / f"{name}-studio.png", outdir / f"{name}-blog.png"
            subprocess.run(["magick", str(a), str(b), "-background", "#000", "-gravity", "north", "+append", str(outdir / f"{name}-side.png")], check=True)
            diff = subprocess.run(
                ["magick", "compare", "-metric", "AE", "-fuzz", "8%", str(a), str(b), "-compose", "src", str(outdir / f"{name}-diff.png")],
                capture_output=True, text=True,
            )
            size = subprocess.run(["magick", "identify", "-format", "%wx%h ", str(a), str(b)], capture_output=True, text=True).stdout
            print(f"{name}: studio/blog {size}, 不同像素 {diff.stderr.strip()}")
        browser.close()


if __name__ == "__main__":
    main()
