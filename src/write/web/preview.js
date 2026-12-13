// 快速预览: markdown-it + 前置元数据 + KaTeX + Prism, 博客的 GitHub 提示块与 ::: 提示块; 不认识的 MDX 组件显示占位
'use strict';

const doc = document.getElementById('doc');
const base = document.getElementById('docBase');
let offset = 0;        // 前置元数据占的行数
let lock = 0;          // 程序滚动时不回报
let cssKey = '';

const LANG_ALIAS = { 'c++': 'cpp', cxx: 'cpp', h: 'c', hpp: 'cpp', sh: 'bash', shell: 'bash', zsh: 'bash', py: 'python',
  ts: 'typescript', js: 'javascript', yml: 'yaml', ps1: 'powershell', md: 'markdown', mdx: 'markdown', rs: 'rust',
  html: 'markup', xml: 'markup', svg: 'markup', dockerfile: 'docker', cs: 'csharp', kt: 'kotlin', asm: 'nasm' };

const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);

const md = window.markdownit({
  html: true,
  linkify: true,
  highlight(code, info) {
    const name = (info || '').toLowerCase();
    const lang = LANG_ALIAS[name] || name;
    const g = window.Prism.languages[lang];
    return g ? window.Prism.highlight(code, g, lang) : esc(code);
  },
});
md.use(window.texmath, { engine: window.katex, delimiters: ['dollars', 'beg_end'], katexOptions: { throwOnError: false, strict: false } });

// Docusaurus 的 :::tip 标题 ... :::
for (const kind of ['note', 'tip', 'info', 'warning', 'danger', 'caution', 'details']) {
  md.use(window.markdownitContainer, kind, {
    render(tokens, i) {
      const t = tokens[i];
      if (t.nesting !== 1) return kind === 'details' ? '</details>\n' : '</div></div>\n';
      const title = t.info.trim().slice(kind.length).trim();
      const line = t.map ? ` data-line="${t.map[0] + offset}"` : '';
      if (kind === 'details') return `<details${line}><summary>${md.renderInline(title || '详情')}</summary>\n`;
      return `<div class="admonition admonition-${kind}"${line}><div class="admonition-heading">${md.renderInline(title || kind.toUpperCase())}</div><div class="admonition-content">\n`;
    },
  });
}

// 源码行号挂到块元素上, 滚动同步用
md.core.ruler.push('hx_lines', (state) => {
  for (const t of state.tokens) {
    if (t.map && (t.nesting === 1 || t.type === 'fence' || t.type === 'code_block' || t.type === 'html_block' || t.type === 'hr' || t.type === 'math_block' || t.type === 'math_block_eqno')) {
      t.attrSet('data-line', String(t.map[0] + offset));
    }
  }
});

// > [!TIP] 写法 (remark-github-alerts)
md.core.ruler.push('hx_alerts', (state) => {
  const tk = state.tokens;
  for (let i = 0; i < tk.length; ++i) {
    if (tk[i].type !== 'blockquote_open') continue;
    const inline = tk[i + 2];
    const m = inline && inline.type === 'inline' && /^\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\]\s*/i.exec(inline.content);
    if (!m) continue;
    const kind = m[1].toLowerCase();
    tk[i].attrJoin('class', 'alert alert-' + kind);
    tk[i].attrSet('data-alert', m[1].toUpperCase());
    inline.content = inline.content.slice(m[0].length);
    if (inline.children && inline.children.length) {
      const first = inline.children[0];
      first.content = first.content.replace(/^\[!\w+\]\s*/, '');
      if (!first.content && inline.children[1] && inline.children[1].type === 'softbreak') inline.children.splice(0, 2);
    }
  }
});

// ![说明 ##w800##](图): 博客用 ##w数字## 指定宽度
const defaultImage = md.renderer.rules.image;
md.renderer.rules.image = (tokens, idx, opts, env, self) => {
  const t = tokens[idx];
  const alt = t.content || '';
  const w = /##w(\d+)##/.exec(alt);
  if (w) {
    t.children = [];
    t.content = alt.replace(w[0], '').trim();
    t.attrSet('style', `max-width:min(100%,${w[1]}px)`);
  }
  return defaultImage(tokens, idx, opts, env, self);
};

// 认不出的 MDX 组件: <Foo ...> 换成带名字的框, 不让它变成一段乱码
function mdx(html, block) {
  const box = block ? 'div' : 'span';
  return html
    .replace(/<!--\s*truncate\s*-->/g, '<div class="truncate">以上为摘要</div>')
    .replace(/<([A-Z][\w.]*)((?:\s[^<>]*?)?)\/>/g, (_, n) => `<${box} class="mdx-ph" data-name="${n}">${n}</${box}>`)
    .replace(/<([A-Z][\w.]*)((?:\s[^<>]*?)?)>/g, (_, n) => `<${box} class="mdx-box"><span class="mdx-label">${n}</span>`)
    .replace(/<\/([A-Z][\w.]*)>/g, `</${box}>`);
}
for (const [rule, block] of [['html_block', true], ['html_inline', false]]) {
  const orig = md.renderer.rules[rule];
  md.renderer.rules[rule] = (tokens, idx, ...rest) => {
    tokens[idx].content = mdx(tokens[idx].content, block);
    const out = orig(tokens, idx, ...rest);
    const line = tokens[idx].attrGet && tokens[idx].attrGet('data-line');
    return block && line ? `<div data-line="${line}">${out}</div>` : out;
  };
}

function splitFrontMatter(text) {
  const m = /^---\r?\n([\s\S]*?)\r?\n---\r?\n?/.exec(text);
  if (!m) return { meta: null, body: text, lines: 0 };
  let meta = null;
  try { meta = window.jsyaml.load(m[1]) || {}; } catch (e) { meta = { __error: e.message }; }
  return { meta, body: text.slice(m[0].length), lines: m[0].split('\n').length - 1 };
}

function header(meta) {
  if (!meta) return '';
  if (meta.__error) return `<div class="fm-error">前置元数据有误: ${esc(meta.__error)}</div>`;
  const tags = [].concat(meta.tags || []).map((t) => `<span class="tag">${esc(String(t))}</span>`).join('');
  const date = meta.date ? esc(meta.date instanceof Date ? meta.date.toISOString().replace('T', ' ').slice(0, 19) : String(meta.date)) : '';
  return `<header class="post-header" data-line="0"><h1>${esc(String(meta.title || ''))}</h1>` +
    `<div class="meta">${date}${meta.authors ? ' · ' + esc(String(meta.authors)) : ''}</div><div class="tags">${tags}</div></header>`;
}

// import / export 行只在 MDX 编译期有意义, 换成空行保住行号
function stripEsm(body) {
  return body.replace(/^(import|export)\s[^\n]*$/gm, '');
}

// 代码块里的内容不动
function jsxBlocks(body) {
  const fence = /^[ \t]*(`{3,}|~{3,})[^\n]*\n[\s\S]*?^[ \t]*\1[ \t]*$/gm;
  let out = '';
  let from = 0;
  for (let m; (m = fence.exec(body));) {
    out += jsxSegment(body.slice(from, m.index)) + m[0];
    from = m.index + m[0].length;
  }
  return out + jsxSegment(body.slice(from));
}

// 行首的 JSX 标签 (可跨行, 属性里可有 {...} 与 <>...</>) 换成占位, 换掉的部分补同样多的换行保住行号
function jsxSegment(body) {
  const re = /^[ \t]*<([A-Z][\w.]*)/gm;
  let out = '';
  let from = 0;
  for (let m; (m = re.exec(body));) {
    if (m.index < from) continue;
    let i = m.index + m[0].length;
    let depth = 0;
    let quote = '';
    for (; i < body.length; ++i) {
      const c = body[i];
      if (quote) { if (c === quote) quote = ''; continue; }
      if (c === '"' || c === "'" || c === '`') quote = c;
      else if (c === '{') ++depth;
      else if (c === '}') --depth;
      else if (c === '>' && depth === 0) break;
    }
    if (i >= body.length) break;
    const self = body[i - 1] === '/';
    const span = body.slice(m.index, i + 1);
    const pad = '\n'.repeat((span.match(/\n/g) || []).length);
    const name = m[1];
    const html = self ? `<div class="mdx-ph" data-name="${name}">${name}</div>` : `<div class="mdx-box"><span class="mdx-label">${name}</span>`;
    out += body.slice(from, m.index) + html + pad;
    from = i + 1;
    re.lastIndex = from;
  }
  return out + body.slice(from);
}

function setCss(list) {
  const key = list.join('|');
  if (key === cssKey) return;
  cssKey = key;
  document.querySelectorAll('link[data-blog]').forEach((l) => l.remove());
  for (const href of list) {
    const l = document.createElement('link');
    l.rel = 'stylesheet';
    l.href = href;
    l.dataset.blog = '1';
    document.head.append(l);
  }
}

function render(m) {
  setCss(m.css || []);
  if (m.uiFont) document.documentElement.style.setProperty('--hx-ui-font', JSON.stringify(m.uiFont));
  base.href = m.base || './';
  const { meta, body, lines } = splitFrontMatter(m.text || '');
  offset = lines;
  const keep = document.scrollingElement.scrollTop;
  let html;
  try { html = header(meta) + md.render(jsxBlocks(stripEsm(body))); } catch (e) { html = `<pre class="fm-error">${esc(String(e))}</pre>`; }
  doc.innerHTML = m.text ? html : '<p class="empty">没有打开的文档</p>';
  if (m.line) scrollToLine(m.line); else document.scrollingElement.scrollTop = keep;
}

function marks() {
  return [...doc.querySelectorAll('[data-line]')].map((el) => ({ el, line: Number(el.dataset.line) }));
}

// 编辑器顶行 (1 起) -> 预览位置, 在相邻两个块之间按行插值
function scrollToLine(line) {
  const target = line - 1;
  const ms = marks();
  if (!ms.length) return;
  let prev = ms[0];
  let next = null;
  for (const m of ms) {
    if (m.line <= target) prev = m; else { next = m; break; }
  }
  const top = (el) => el.getBoundingClientRect().top + window.scrollY;
  let y = top(prev.el);
  if (next && next.line > prev.line) y += (top(next.el) - y) * (target - prev.line) / (next.line - prev.line);
  lock = Date.now() + 200;
  window.scrollTo(0, Math.max(0, y - 8));
}

window.addEventListener('scroll', () => {
  if (Date.now() < lock) return;
  const ms = marks();
  const y = window.scrollY + 8;
  let line = 0;
  for (const m of ms) {
    const t = m.el.getBoundingClientRect().top + window.scrollY;
    if (t <= y) line = m.line; else break;
  }
  parent.postMessage({ type: 'scroll', line: line + 1 }, '*');
}, { passive: true });

document.addEventListener('click', (e) => {
  const a = e.target.closest('a[href]');
  if (!a) return;
  e.preventDefault();
  if (/^https?:/.test(a.href)) parent.postMessage({ type: 'link', href: a.href }, '*');
});

window.addEventListener('message', (e) => {
  const m = e.data || {};
  if (m.type === 'render') render(m);
  else if (m.type === 'scroll') scrollToLine(m.line);
});
parent.postMessage({ type: 'ready' }, '*');
