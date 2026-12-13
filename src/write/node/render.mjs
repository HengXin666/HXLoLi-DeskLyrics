// 写作页预览的渲染进程: 用博客仓库自己的 Docusaurus 配置与 mdx-loader 把当前这一篇编成和博客文章页一样的 HTML
// 用法: node render.mjs <博客仓库> <线上地址> <样式缓存目录>; stdin 每行一个 {id, rel, text}, 只渲染最新的一个; stdout 每行一个 JSON
import path from 'node:path';
import readline from 'node:readline';
import { pathToFileURL } from 'node:url';
import { cachedStyles, fetchStyles } from './blog_css.mjs';
import { loadSite } from './blog_site.mjs';
import { pageParts } from './page.mjs';
import { blogComponents } from './theme_blog.mjs';
import { codeComponents } from './theme_code.mjs';
import { mdComponents } from './theme_md.mjs';

const [repo, liveBase, cacheDir] = process.argv.slice(2).map((a, i) => (i === 1 ? a : path.resolve(a)));
const send = (o) => process.stdout.write(JSON.stringify(o) + '\n');
// stdout 只走协议; 插件打的日志改到 stderr
console.log = console.info = console.error;
const GROUPED_FENCE = /^[ \t]*(`{3,}|~{3,})[^\n]*\[.+?-.+\][^\n]*$/m;

let lineOffset = 0;
// 顶层块挂上源码行号 (1 起, 算上前置元数据), 预览与编辑器滚动同步用
const rehypeLines = () => (tree) => {
  for (const node of tree.children || []) {
    const line = node.position && node.position.start.line + lineOffset;
    if (!line) continue;
    if (node.type === 'element') node.properties = { ...node.properties, dataLine: line };
    else if (node.type === 'mdxJsxFlowElement') node.attributes.push({ type: 'mdxJsxAttribute', name: 'data-line', value: String(line) });
  }
};

async function setup() {
  const site = await loadSite(repo);
  const React = site.req('react');
  const runtime = site.req('react/jsx-runtime');
  const { renderToStaticMarkup } = site.req('react-dom/server');
  const mod = (rel) => site.req(path.join(repo, 'node_modules/@docusaurus', rel));
  const { compileToJSX } = mod('mdx-loader/lib/utils.js');
  const footnoteIDFixer = mod('plugin-content-blog/lib/remark/footnoteIDFixer.js').default;
  const { parseFrontMatter } = site.req('@docusaurus/utils');
  const h = React.createElement;
  const code = codeComponents(site, React);
  const md = mdComponents(site, React);
  const page = pageParts(site, React, repo);
  const blog = site.blog;
  // 博客插件 createMDXLoaderItem 的选项; transformImage 等生成的 require() 由下面的 require 换成本地文件地址
  const options = {
    admonitions: blog.admonitions ?? true,
    remarkPlugins: blog.remarkPlugins || [],
    rehypePlugins: [...(blog.rehypePlugins || []), rehypeLines],
    recmaPlugins: blog.recmaPlugins || [],
    beforeDefaultRemarkPlugins: [footnoteIDFixer, ...(blog.beforeDefaultRemarkPlugins || [])],
    beforeDefaultRehypePlugins: blog.beforeDefaultRehypePlugins || [],
    staticDirs: site.siteConfig.staticDirectories.map((d) => path.resolve(repo, d)),
    siteDir: repo,
    removeContentTitle: true,
    markdownConfig: site.siteConfig.markdown,
    outputFormat: 'function-body',
  };
  const base = { ...md, ...code.components, ...blogComponents(site, React) };

  // 博客给 MDX 文章用的组件 (知识库笔记组件等) 没有静态版本, 画一个带名字的框
  const placeholder = (name) => (props) => h('div', { className: 'hx-preview-ph', 'data-name': name }, props.children);

  return async ({ rel, text }) => {
    const abs = path.resolve(repo, rel);
    const { frontMatter, content } = await site.siteConfig.markdown.parseFrontMatter({ filePath: abs, fileContent: text, defaultParseFrontMatter: parseFrontMatter });
    lineOffset = text.split('\n').length - content.split('\n').length;
    const mdx = /\.mdx$/i.test(abs);
    // MDX 的 import/export 只在博客的 webpack 里有意义; 换成空行保住行号
    const source = mdx ? content.replace(/^(import|export)\s[^\n]*$/gm, '') : content;
    const result = await compileToJSX({ filePath: abs, fileContent: source, frontMatter, options, compilerName: 'client' });
    const dir = path.dirname(abs);
    const require = (spec) => ({ default: pathToFileURL(path.resolve(dir, decodeURIComponent(spec.slice(spec.lastIndexOf('!') + 1).split('?')[0]))).href });
    const exports = new Function('require', `return function () {\n${result.content}\n}`)(require);
    const components = { ...base };
    if (mdx) for (const m of source.matchAll(/<([A-Z][\w]*)/g)) components[m[1]] ??= placeholder(m[1]);
    const Content = exports({ ...runtime, useMDXComponents: () => components }).default;
    const article = () =>
      page.layout(
        h('article', { className: '' },
          page.header(frontMatter, rel, content, result.data && result.data.contentTitle),
          h('div', { id: '__blog-post-container', className: 'markdown' }, h(Content)),
          page.footer(frontMatter, abs)),
        page.after(md.a),
      );
    if (GROUPED_FENCE.test(source)) {
      code.begin(true);
      renderToStaticMarkup(article());
    }
    code.begin(false);
    // React 把图片的 preload 提到最前, 博客页面在 <head> 里; 预览不需要
    return { html: renderToStaticMarkup(article()).replace(/^(<link rel="preload"[^>]*>)+/, ''), title: frontMatter.title || '' };
  };
}

async function main() {
  send({ type: 'css', css: cachedStyles(repo, cacheDir) });
  fetchStyles(liveBase, cacheDir)
    .then((css) => send({ type: 'css', css }))
    .catch((e) => send({ type: 'cssError', error: String(e.message || e) }));

  let render;
  try {
    render = await setup();
  } catch (e) {
    send({ type: 'fatal', error: String((e && e.stack) || e) });
    process.exit(1);
  }
  send({ type: 'ready' });

  let pending = null;
  let busy = false;
  const pump = async () => {
    if (busy || !pending) return;
    busy = true;
    const req = pending;
    pending = null;
    const t0 = performance.now();
    try {
      const out = await render(req);
      send({ type: 'html', id: req.id, rel: req.rel, ...out, ms: Math.round(performance.now() - t0) });
    } catch (e) {
      send({ type: 'error', id: req.id, rel: req.rel, error: String((e && e.message) || e).replaceAll(repo + path.sep, '') });
    }
    busy = false;
    pump();
  };
  readline.createInterface({ input: process.stdin }).on('line', (line) => {
    try {
      pending = JSON.parse(line);
    } catch {
      return;
    }
    pump();
  });
  process.stdin.on('end', () => process.exit(0));
}

main();
