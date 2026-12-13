// 写作窗口主体: 桥, Monaco 编辑器, 标签页, 文件树, 自动保存, 预览联动, 图片粘贴; snippets 在 snippets.js
'use strict';

const S = { hx: null, info: null, cfg: null, monaco: null, editor: null, tabs: [], active: null, syncLock: 0 };
const $ = (id) => document.getElementById(id);

// QWebChannel 的方法是回调式, 包成 Promise
function call(method, ...args) {
  return new Promise((resolve) => S.hx[method](...args, resolve));
}

function toast(text, isErr = false, ms = 3200) {
  const t = $('toast');
  t.textContent = text;
  t.className = isErr ? 'err' : '';
  t.hidden = false;
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => { t.hidden = true; }, ms);
}

function uiPref(key, fallback) {
  const ui = (S.cfg && S.cfg.ui) || {};
  return ui[key] === undefined ? fallback : ui[key];
}

// ---------- 标签页 ----------
function tabOf(rel) { return S.tabs.find((t) => t.rel === rel); }

function persistTabs() {
  localStorage.setItem('hx.tabs', JSON.stringify(S.tabs.map((t) => t.rel)));
  localStorage.setItem('hx.active', S.active ? S.active.rel : '');
}

function renderTabs() {
  const nav = $('tabs');
  nav.textContent = '';
  for (const t of S.tabs) {
    const el = document.createElement('div');
    el.className = 'tab' + (t === S.active ? ' active' : '') + (t.dirty ? ' dirty' : '');
    el.title = t.rel;
    const name = document.createElement('span');
    name.className = 'name';
    name.textContent = t.rel.split('/').pop();
    const x = document.createElement('span');
    x.className = 'x';
    x.textContent = '×';
    x.onclick = (e) => { e.stopPropagation(); closeTab(t); };
    el.append(name, x);
    el.onclick = () => activate(t);
    el.onauxclick = (e) => { if (e.button === 1) closeTab(t); };
    nav.append(el);
  }
  $('empty').hidden = !!S.active;
  $('editor').style.visibility = S.active ? 'visible' : 'hidden';
  $('stPath').textContent = S.active ? S.active.rel : '';
  document.querySelectorAll('#tree .node.file').forEach((n) => n.classList.toggle('active', !!S.active && n.dataset.rel === S.active.rel));
  persistTabs();
}

async function openDoc(rel, line, column) {
  let t = tabOf(rel);
  if (!t) {
    const r = await call('read', rel);
    if (r.error) { toast(r.error, true); return; }
    const lang = rel.endsWith('.mdx') ? 'mdx' : 'markdown';
    const model = S.monaco.editor.createModel(r.text, lang);
    t = { rel, model, mtime: r.mtime, dirUrl: r.dirUrl, dirty: false, view: null, timer: 0 };
    model.onDidChangeContent(() => onEdit(t));
    S.tabs.push(t);
  }
  activate(t);
  if (line) {
    S.editor.setPosition({ lineNumber: line, column: column || 1 });
    S.editor.revealLineInCenter(line);
  }
  S.editor.focus();
}

function activate(t) {
  if (S.active && S.active !== t) S.active.view = S.editor.saveViewState();
  S.active = t;
  $('conflict').hidden = !t.conflict;
  S.editor.setModel(t.model);
  if (t.view) S.editor.restoreViewState(t.view);
  renderTabs();
  updateWords();
  renderPreview(true);
  window.dispatchEvent(new CustomEvent('hx-active'));
}

async function closeTab(t) {
  if (t.dirty) await save(t);
  const i = S.tabs.indexOf(t);
  S.tabs.splice(i, 1);
  t.model.dispose();
  if (S.active === t) {
    S.active = null;
    const next = S.tabs[Math.min(i, S.tabs.length - 1)];
    if (next) activate(next); else { S.editor.setModel(null); renderTabs(); renderPreview(true); }
  } else renderTabs();
}

// ---------- 保存 ----------
function setSaveState(text) { $('saveState').textContent = text; }

function onEdit(t) {
  if (t.reloading) return;
  t.dirty = true;
  renderTabs();
  setSaveState('未保存');
  clearTimeout(t.timer);
  t.timer = setTimeout(() => save(t), uiPref('autosaveMs', 800));
  if (t === S.active) { updateWords(); renderPreview(false); }
}

async function save(t, force = false) {
  clearTimeout(t.timer);
  if (!t.dirty && !force) return;
  const r = await call('write', t.rel, t.model.getValue(), force ? 0 : t.mtime);
  if (r.conflict) {
    t.conflict = true;
    if (t === S.active) $('conflict').hidden = false;
    setSaveState('外部有改动, 未保存');
    return;
  }
  if (r.error) { toast('保存失败: ' + r.error, true); return; }
  t.mtime = r.mtime;
  t.dirty = false;
  t.conflict = false;
  if (t === S.active) $('conflict').hidden = true;
  renderTabs();
  setSaveState('已保存 ' + new Date().toLocaleTimeString('zh-CN', { hour12: false }));
}

async function reloadFromDisk(t) {
  const r = await call('read', t.rel);
  if (r.error) return;
  t.reloading = true;
  t.model.pushEditOperations([], [{ range: t.model.getFullModelRange(), text: r.text }], () => null);
  t.reloading = false;
  t.mtime = r.mtime;
  t.dirty = false;
  t.conflict = false;
  if (t === S.active) { $('conflict').hidden = true; renderPreview(false); updateWords(); }
  renderTabs();
}

// 回到窗口时看外部 (VSCode, git) 有没有改过打开的文件
async function checkExternal() {
  for (const t of S.tabs) {
    const s = await call('stat', t.rel);
    if (!s.exists || s.mtime === t.mtime) continue;
    if (t.dirty) { t.conflict = true; if (t === S.active) $('conflict').hidden = false; } else await reloadFromDisk(t);
  }
}

// ---------- 字数 ----------
function countWords(text) {
  const body = text.replace(/^---\n[\s\S]*?\n---\n?/, '');
  const cjk = (body.match(/[\u3400-\u9fff\uf900-\ufaff\u3040-\u30ff]/g) || []).length;
  const latin = (body.match(/[A-Za-z0-9_]+(?:['-][A-Za-z0-9_]+)*/g) || []).length;
  return cjk + latin;
}

function updateWords() {
  $('stWords').textContent = S.active ? countWords(S.active.model.getValue()) + ' 字' : '';
}

// ---------- 预览 ----------
function previewWin() { return $('previewFrame').contentWindow; }

function renderPreview(jump) {
  if (document.body.classList.contains('no-preview')) return;
  clearTimeout(renderPreview.timer);
  renderPreview.timer = setTimeout(() => {
    const t = S.active;
    previewWin().postMessage({
      type: 'render',
      text: t ? t.model.getValue() : '',
      base: t ? t.dirUrl : '',
      css: (S.info && S.info.css) || [],
      line: jump && S.editor ? topLine() : 0,
    }, '*');
  }, jump ? 0 : 120);
}

function topLine() {
  const r = S.editor.getVisibleRanges();
  return r.length ? r[0].startLineNumber : 1;
}

window.addEventListener('message', (e) => {
  const m = e.data || {};
  if (m.type === 'ready') renderPreview(true);
  else if (m.type === 'scroll' && S.editor && Date.now() > S.syncLock) {
    S.syncLock = Date.now() + 150;
    S.editor.setScrollTop(S.editor.getTopForLineNumber(m.line));
  } else if (m.type === 'link') S.hx.openUrl(m.href);
});

// ---------- 图片 ----------
function readBase64(file) {
  return new Promise((resolve) => {
    const fr = new FileReader();
    fr.onload = () => resolve(String(fr.result).split(',')[1] || '');
    fr.readAsDataURL(file);
  });
}

async function insertImages(files) {
  const t = S.active;
  if (!t) return;
  const links = [];
  for (const f of files) {
    const ext = (f.name.split('.').pop() || f.type.split('/')[1] || 'png').replace('jpeg', 'jpg');
    const r = await call('saveAsset', t.rel, await readBase64(f), ext, f.name || 'image');
    if (r.error) { toast(r.error, true); return; }
    links.push(r.link);
  }
  const sel = S.editor.getSelection();
  S.editor.executeEdits('hx-image', [{ range: sel, text: links.join('\n'), forceMoveMarkers: true }]);
  toast('已保存 ' + links.length + ' 张图片');
}

function wireImages() {
  const el = $('editor');
  el.addEventListener('paste', (e) => {
    const files = [...(e.clipboardData ? e.clipboardData.files : [])].filter((f) => f.type.startsWith('image/'));
    if (!files.length) return;
    e.preventDefault();
    e.stopPropagation();
    insertImages(files);
  }, true);
  el.addEventListener('dragover', (e) => { if (e.dataTransfer.types.includes('Files')) e.preventDefault(); }, true);
  el.addEventListener('drop', (e) => {
    const files = [...e.dataTransfer.files].filter((f) => f.type.startsWith('image/'));
    if (!files.length) return;
    e.preventDefault();
    e.stopPropagation();
    const pos = S.editor.getTargetAtClientPoint(e.clientX, e.clientY);
    if (pos && pos.position) S.editor.setPosition(pos.position);
    insertImages(files);
  }, true);
}

// ---------- 文件树 ----------
async function fillDir(container, rel, depth) {
  const items = await call('list', rel);
  container.textContent = '';
  for (const it of items) {
    const node = document.createElement('div');
    node.className = 'node ' + (it.dir ? 'dir' : 'file');
    node.dataset.rel = it.rel;
    node.style.paddingLeft = (6 + depth * 12) + 'px';
    const tw = document.createElement('span');
    tw.className = 'tw';
    tw.textContent = it.dir ? '▸' : '';
    const name = document.createElement('span');
    name.textContent = it.name;
    node.append(tw, name);
    container.append(node);
    if (!it.dir) { node.onclick = () => openDoc(it.rel); continue; }
    const kids = document.createElement('div');
    kids.hidden = true;
    container.append(kids);
    node.onclick = async () => {
      kids.hidden = !kids.hidden;
      tw.textContent = kids.hidden ? '▸' : '▾';
      if (!kids.hidden && !kids.childElementCount) await fillDir(kids, it.rel, depth + 1);
    };
  }
}

// 展开到某个文件所在的目录
async function revealInTree(rel) {
  const parts = rel.split('/');
  for (let i = 1; i < parts.length; ++i) {
    const dir = parts.slice(0, i).join('/');
    const node = document.querySelector(`#tree .node.dir[data-rel="${CSS.escape(dir)}"]`);
    if (!node) continue;
    const kids = node.nextElementSibling;
    if (kids.hidden || !kids.childElementCount) {
      kids.hidden = false;
      node.firstChild.textContent = '▾';
      await fillDir(kids, dir, i);
    }
  }
  renderTabs();
}

async function refreshInfo() {
  S.info = await call('info');
  S.cfg = await call('config');
  $('profileName').textContent = S.info.profile || '写作';
  $('noRepo').hidden = S.info.hasRepo;
  await fillDir($('treeBody'), '', 0);
  if (S.editor) {
    S.editor.updateOptions({
      fontSize: uiPref('fontSize', 15),
      wordWrap: uiPref('wordWrap', true) ? 'on' : 'off',
      quickSuggestions: snippetSuggestOption(),
    });
    if (Snip.key) loadSnippets();
  }
  window.dispatchEvent(new CustomEvent('hx-info'));
  renderPreview(true);
}

// ---------- 启动 ----------
function snippetSuggestOption() {
  return uiPref('snippetSuggest', true) ? { other: 'on', comments: 'off', strings: 'off' } : false;
}

function defineTheme(monaco) {
  monaco.editor.defineTheme('hx-dark', {
    base: 'vs-dark',
    inherit: true,
    rules: [
      { token: 'keyword', foreground: 'ff88ff', fontStyle: 'bold' },
      { token: 'strong', fontStyle: 'bold', foreground: 'ffd6ff' },
      { token: 'emphasis', fontStyle: 'italic' },
      { token: 'string.link', foreground: '7cc4ff' },
      { token: 'variable', foreground: 'ffc440' },
      { token: 'comment', foreground: '7a7380' },
      { token: 'tag', foreground: 'ff9de2' },
      { token: 'meta', foreground: 'b39ddb' },
    ],
    colors: {
      'editor.background': '#121212',
      'editor.foreground': '#ececef',
      'editorLineNumber.foreground': '#4a4452',
      'editorLineNumber.activeForeground': '#ff88ff',
      'editor.selectionBackground': '#ff88ff40',
      'editor.lineHighlightBackground': '#ffffff08',
      'editorCursor.foreground': '#ff88ff',
      'editorWidget.background': '#17151a',
      'scrollbarSlider.background': '#ffffff18',
    },
  });
}

// MDX: Markdown 之上加 import/export 行与 JSX 组件标签
function registerMdx(monaco) {
  monaco.languages.register({ id: 'mdx', extensions: ['.mdx'] });
  require(['vs/basic-languages/markdown/markdown'], ({ conf, language }) => {
    const root = [[/^(import|export)\b.*$/, 'keyword'], [/<\/?[A-Z][\w.]*/, 'tag'], ...language.tokenizer.root];
    monaco.languages.setMonarchTokensProvider('mdx', { ...language, tokenizer: { ...language.tokenizer, root } });
    monaco.languages.setLanguageConfiguration('mdx', conf);
  });
}

function boot(monaco) {
  S.monaco = monaco;
  defineTheme(monaco);
  registerMdx(monaco);
  S.editor = monaco.editor.create($('editor'), {
    model: null,
    theme: 'hx-dark',
    automaticLayout: true,
    fontFamily: '"JetBrains Mono", "Noto Sans Mono CJK SC", monospace',
    fontSize: uiPref('fontSize', 15),
    lineHeight: 1.7,
    wordWrap: uiPref('wordWrap', true) ? 'on' : 'off',
    minimap: { enabled: false },
    renderWhitespace: 'none',
    unicodeHighlight: { ambiguousCharacters: false, invisibleCharacters: false },
    padding: { top: 14, bottom: 14 },
    smoothScrolling: true,
    scrollBeyondLastLine: true,
    // 只有 snippets 提供补全, 不收正文里的词; 输入前缀时弹出, Tab / Enter 展开
    quickSuggestions: snippetSuggestOption(),
    wordBasedSuggestions: 'off',
    suggest: { showWords: false },
    occurrencesHighlight: 'off',
  });
  S.editor.onDidScrollChange(() => {
    if (Date.now() <= S.syncLock) return;
    S.syncLock = Date.now() + 150;
    previewWin().postMessage({ type: 'scroll', line: topLine() }, '*');
  });
  S.editor.onDidChangeCursorPosition((e) => {
    $('stPos').textContent = `行 ${e.position.lineNumber}, 列 ${e.position.column}`;
  });
  S.editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyS, () => S.active && save(S.active, false));
  S.editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyW, () => S.active && closeTab(S.active));
  wireImages();
  registerSnippets(monaco);
  $('btnReload').onclick = () => S.active && reloadFromDisk(S.active);
  $('btnOverwrite').onclick = () => S.active && save(S.active, true);
  // 回到窗口时外部 (VSCode) 可能改过文件或 snippets
  window.addEventListener('focus', () => { checkExternal(); loadSnippets(); });
  window.addEventListener('beforeunload', () => S.tabs.forEach((t) => t.dirty && save(t)));
  start();
}

async function start() {
  await refreshInfo();
  const saved = JSON.parse(localStorage.getItem('hx.tabs') || '[]');
  for (const rel of saved) {
    const s = await call('stat', rel);
    if (s.exists) await openDoc(rel);
  }
  const act = localStorage.getItem('hx.active');
  if (act && tabOf(act)) activate(tabOf(act));
  renderTabs();
  S.hx.request.connect((req) => window.dispatchEvent(new CustomEvent('hx-request', { detail: req })));
  S.hx.configChanged.connect(refreshInfo);
  for (const req of await call('takePending')) window.dispatchEvent(new CustomEvent('hx-request', { detail: req }));
  window.__hxReady = true;
}

new QWebChannel(qt.webChannelTransport, (ch) => {
  S.hx = ch.objects.hx;
  // Worker 从 file:// 起不来, 直接让 Monaco 在主线程跑; Markdown 不需要语言服务, 足够
  window.MonacoEnvironment = { getWorker() { throw new Error('no workers from file://'); } };
  require.config({ paths: { vs: 'vendor/monaco/vs' } });
  require(['vs/nls.messages.zh-cn'], () => require(['vs/editor/editor.main'], () => boot(window.monaco)));
});
