// 博客构建出的样式表 (Infima, 主题 CSS 模块, custom.css, KaTeX 等打成的一份): 从线上站点取并缓存, 取不到用缓存或仓库里的 build/
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const STYLES = /href="([^"]*assets\/css\/styles\.[0-9a-f]+\.css)"/;

function newest(dir, re) {
  try {
    const files = fs.readdirSync(dir).filter((f) => re.test(f)).map((f) => path.join(dir, f));
    files.sort((a, b) => fs.statSync(b).mtimeMs - fs.statSync(a).mtimeMs);
    return files[0] || null;
  } catch {
    return null;
  }
}

// 已有的: 缓存优先 (它来自线上, 比本地 build/ 新), 都没有时为空
export function cachedStyles(repo, cacheDir) {
  const file = newest(cacheDir, /^styles\.[0-9a-f]+\.css$/) || newest(path.join(repo, 'build/assets/css'), /^styles\.[0-9a-f]+\.css$/);
  return file ? [pathToFileURL(file).href] : [];
}

// woff2 字体下到本地: 预览页是 file://, 跨源取线上字体会被 CORS 拦下 (KaTeX 公式会退回系统字体)
async function localFonts(css, dir) {
  const urls = [...new Set([...css.matchAll(/url\((['"]?)(https?:[^'")]+\.woff2)\1\)/g)].map((m) => m[2]))];
  fs.mkdirSync(dir, { recursive: true });
  const local = new Map();
  await Promise.all(urls.map(async (u) => {
    const file = path.join(dir, path.basename(new URL(u).pathname));
    if (!fs.existsSync(file)) {
      const res = await fetch(u, { signal: AbortSignal.timeout(30000) });
      if (!res.ok) return;
      fs.writeFileSync(file, Buffer.from(await res.arrayBuffer()));
    }
    local.set(u, pathToFileURL(file).href);
  }));
  return css.replace(/https?:[^'")]+\.woff2/g, (u) => local.get(u) || u);
}

// 线上首页引用的样式表; 和缓存同名就不再下载. url(...) 改成线上的绝对地址, 字体另外下到本地
export async function fetchStyles(liveBase, cacheDir) {
  const base = liveBase.endsWith('/') ? liveBase : liveBase + '/';
  const page = await fetch(base, { signal: AbortSignal.timeout(15000) });
  if (!page.ok) throw new Error(`${base}: HTTP ${page.status}`);
  const m = STYLES.exec(await page.text());
  if (!m) throw new Error(`${base}: 找不到 styles.*.css`);
  const url = new URL(m[1], base);
  const file = path.join(cacheDir, path.basename(url.pathname));
  if (!fs.existsSync(file)) {
    const res = await fetch(url, { signal: AbortSignal.timeout(30000) });
    if (!res.ok) throw new Error(`${url}: HTTP ${res.status}`);
    const css = await localFonts(
      (await res.text()).replace(/url\((['"]?)(?!data:|https?:|#)([^'")]+)\1\)/g, (_, q, u) => `url(${q}${new URL(u, url).href}${q})`),
      path.join(cacheDir, 'fonts'),
    );
    fs.writeFileSync(file + '.part', css);
    fs.renameSync(file + '.part', file);
    for (const old of fs.readdirSync(cacheDir)) if (old !== path.basename(file) && old.startsWith('styles.')) fs.rmSync(path.join(cacheDir, old), { force: true });
  }
  return [pathToFileURL(file).href];
}
