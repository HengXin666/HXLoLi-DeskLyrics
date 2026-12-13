// 快速预览: 显示渲染进程按博客流水线编好的文章页, 套博客构建出的样式表; 补上博客页面加载后才有的交互 (details, 选项卡, 复制, 换行)
'use strict';

const root = document.getElementById('__docusaurus');
const note = document.getElementById('hxNote');
const base = document.getElementById('docBase');
let lock = 0; // 程序滚动时不回报
let cssKey = '';
let shown = '';

function setCss(list) {
  const key = list.join('|');
  if (key === cssKey) return;
  cssKey = key;
  document.querySelectorAll('link[data-blog]').forEach((l) => l.remove());
  const first = document.head.querySelector('link');
  for (const href of list) {
    const l = document.createElement('link');
    l.rel = 'stylesheet';
    l.href = href;
    l.dataset.blog = '1';
    l.onload = fitCodeBlocks;
    document.head.insertBefore(l, first);
  }
}

function setNote(text, info) {
  note.hidden = !text;
  note.textContent = text || '';
  note.classList.toggle('info', !!info);
}

// 博客的 useCodeWordWrap: 横向放不下时才显示换行按钮
function fitCodeBlocks() {
  for (const btn of root.querySelectorAll('button[data-hx-wrap]')) {
    const pre = btn.closest('div').parentElement.querySelector('pre');
    btn.hidden = !(pre && (pre.scrollWidth > pre.clientWidth || pre.querySelector('code').style.whiteSpace));
  }
}

function show(m) {
  base.href = m.base || './';
  if (m.html === shown) return;
  const keep = document.scrollingElement.scrollTop;
  root.innerHTML = m.html;
  shown = m.html;
  fitCodeBlocks();
  document.fonts.ready.then(fitCodeBlocks);
  if (m.line) scrollToLine(m.line);
  else document.scrollingElement.scrollTop = keep;
}

function marks() {
  return [...root.querySelectorAll('[data-line]')].map((el) => ({ el, line: Number(el.dataset.line) }));
}

// 编辑器顶行 (1 起) -> 预览位置, 在相邻两个块之间按行插值
function scrollToLine(line) {
  const ms = marks();
  if (!ms.length) return;
  let prev = null;
  let next = null;
  for (const m of ms) {
    if (m.line <= line) prev = m;
    else { next = m; break; }
  }
  const top = (el) => el.getBoundingClientRect().top + window.scrollY;
  let y = prev ? top(prev.el) : 0;
  if (prev && next && next.line > prev.line) y += (top(next.el) - y) * (line - prev.line) / (next.line - prev.line);
  lock = Date.now() + 200;
  window.scrollTo(0, Math.max(0, y - 8));
}

window.addEventListener('scroll', () => {
  if (Date.now() < lock) return;
  const y = window.scrollY + 8;
  let line = 1;
  for (const m of marks()) {
    if (m.el.getBoundingClientRect().top + window.scrollY <= y) line = m.line;
    else break;
  }
  parent.postMessage({ type: 'scroll', line }, '*');
}, { passive: true });

function toggleDetails(d) {
  const box = d.querySelector(':scope > div');
  const open = d.dataset.collapsed === 'true';
  d.dataset.collapsed = String(!open);
  d.open = open;
  Object.assign(box.style, open ? { display: 'block', overflow: 'visible', height: 'auto' } : { display: 'none', overflow: 'hidden', height: '0px' });
}

function selectTab(li) {
  const box = li.closest('[data-hx-tabs]');
  if (box) {
    const [on, off] = box.dataset.hxTabs.split(' ');
    const panels = [...box.children].slice(1);
    [...li.parentElement.children].forEach((b, i) => {
      b.className = b === li ? on : off;
      b.setAttribute('aria-selected', String(b === li));
      panels[i].hidden = b !== li;
    });
    return;
  }
  const list = [...li.parentElement.children];
  const panels = [...li.closest('.tabs-container').querySelector('.margin-top--md').children];
  list.forEach((x, i) => {
    const on = x === li;
    x.classList.toggle('tabs__item--active', on);
    x.setAttribute('aria-selected', String(on));
    x.tabIndex = on ? 0 : -1;
    panels[i].hidden = !on;
  });
  fitCodeBlocks();
}

document.addEventListener('click', (e) => {
  const summary = e.target.closest('summary');
  if (summary && summary.parentElement.dataset.collapsed) {
    e.preventDefault();
    toggleDetails(summary.parentElement);
    return;
  }
  const tab = e.target.closest('[role=tab]');
  if (tab) return selectTab(tab);
  const btn = e.target.closest('button');
  if (btn && btn.dataset.hxCopied !== undefined) {
    const code = btn.closest('div').parentElement.querySelector('code');
    navigator.clipboard.writeText([...code.querySelectorAll('.token-line')].map((l) => l.innerText.replace(/\n$/, '')).join('\n')).catch(() => {});
    if (btn.dataset.hxCopied) btn.classList.add(btn.dataset.hxCopied);
    setTimeout(() => btn.dataset.hxCopied && btn.classList.remove(btn.dataset.hxCopied), 1000);
    return;
  }
  if (btn && btn.dataset.hxWrap !== undefined) {
    const code = btn.closest('div').parentElement.querySelector('code');
    const on = !code.style.whiteSpace;
    code.style.whiteSpace = on ? 'pre-wrap' : '';
    code.style.overflowWrap = on ? 'anywhere' : '';
    if (btn.dataset.hxWrap) btn.classList.toggle(btn.dataset.hxWrap, on);
    return;
  }
  const a = e.target.closest('a[href]');
  if (!a) return;
  if (a.getAttribute('href').startsWith('#')) return;
  e.preventDefault();
  if (/^https?:/.test(a.href)) parent.postMessage({ type: 'link', href: a.href }, '*');
});

window.addEventListener('resize', fitCodeBlocks);

window.addEventListener('message', (e) => {
  const m = e.data || {};
  if (m.uiFont) document.documentElement.style.setProperty('--hx-ui-font', JSON.stringify(m.uiFont));
  if (m.type === 'css') setCss(m.css || []);
  else if (m.type === 'html') { setNote(''); show(m); }
  else if (m.type === 'empty') { shown = ''; root.innerHTML = '<p class="hx-empty">没有打开的文档</p>'; setNote(''); }
  else if (m.type === 'error') setNote(m.error);
  else if (m.type === 'status') setNote(m.text, true);
  else if (m.type === 'scroll') scrollToLine(m.line);
});
parent.postMessage({ type: 'ready' }, '*');
