// 读博客仓库: Docusaurus 站点配置, 博客插件的 remark/rehype 选项, 主题配置, 翻译, CSS 模块类名, 主题里的图标
import fs from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const TC = 'node_modules/@docusaurus/theme-classic/lib/';

// Docusaurus 构建用的 css-loader 规则: [local]_[contenthash:base64:4], xxhash64, 内容是 "相对站点的路径\0类名"
function localIdent(webpack, rel, local) {
  let hash = '';
  for (let tier = 0; hash.length < 4; tier++) {
    const h = webpack.util.createHash('xxhash64');
    const salt = Buffer.allocUnsafe(4);
    salt.writeUInt32LE(tier);
    h.update(salt);
    h.update(Buffer.from(`${rel}\x00${local}`, 'utf8'));
    hash = (hash + h.digest('base64'))
      .replace(/^\d+/, '')
      .replace(/\//g, '_')
      .replace(/[^A-Za-z0-9_]+/g, '')
      .slice(0, 4);
  }
  return `${local}_${hash}`;
}

export async function loadSite(repo) {
  const req = createRequire(path.join(repo, 'package.json'));
  const abs = (rel) => path.join(repo, rel);
  const { loadSiteConfig } = req(abs('node_modules/@docusaurus/core/lib/server/config.js'));
  const { siteConfig } = await loadSiteConfig({ siteDir: repo });
  const { ThemeConfigSchema } = req(abs(TC + 'options.js'));
  const { normalizeThemeConfig } = req('@docusaurus/utils-validation');
  const themeConfig = normalizeThemeConfig(ThemeConfigSchema, siteConfig.themeConfig);
  const preset = siteConfig.presets.find((p) => Array.isArray(p) && String(p[0]).includes('preset-classic'));
  const blog = (preset && preset[1] && preset[1].blog) || {};
  const webpack = req('webpack');

  const modules = new Map();
  // styles.foo 只在该 CSS 模块真的定义了 .foo 时才有值, 和 css-loader 的 exportOnlyLocals 一样
  const cssModule = (rel) => {
    if (!modules.has(rel)) {
      const map = {};
      try {
        const text = fs.readFileSync(abs(rel), 'utf8').replace(/\/\*[\s\S]*?\*\//g, '');
        for (const m of text.matchAll(/\.(-?[_a-zA-Z][\w-]*)/g)) map[m[1]] = localIdent(webpack, rel, m[1]);
      } catch {
        // 博客没有这个模块: 类名都为空
      }
      modules.set(rel, map);
    }
    return modules.get(rel);
  };

  const strings = JSON.parse(
    fs.readFileSync(req.resolve(`@docusaurus/theme-translations/locales/${siteConfig.i18n.defaultLocale}/theme-common.json`), 'utf8'),
  );
  const t = (id, fallback, vars = {}) =>
    (strings[id] || fallback).replace(/\{(\w+)\}/g, (_, k) => (k in vars ? vars[k] : `{${k}}`));

  // 主题组件里的图标: 取 .js 源码里的 viewBox 与 path
  const svg = (rel) => {
    const text = fs.readFileSync(abs(TC + 'theme/' + rel), 'utf8');
    return {
      viewBox: (/viewBox="([^"]+)"/.exec(text) || [])[1],
      paths: [...text.matchAll(/\sd="([^"]+)"/g)].map((m) => m[1]),
      evenodd: /fillRule="evenodd"/.test(text),
    };
  };

  const codeUtils = await import(pathToFileURL(abs('node_modules/@docusaurus/theme-common/lib/utils/codeBlockUtils.js')).href);

  return { req, siteConfig, themeConfig, blog, cssModule, t, svg, codeUtils, TC };
}
