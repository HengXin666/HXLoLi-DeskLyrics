// 写作页的编辑器网页: 桥, Monaco, 标签页状态, 自动保存, 预览联动, 图片粘贴; 外壳 (文件树, 标签栏, 按钮, 对话框) 在主窗口 QML 里
'use strict';

const S = { hx: null, info: null, cfg: null, monaco: null, editor: null, tabs: [], active: null, syncLock: 0 };
const $ = (id) => document.getElementById(id);

// QWebChannel 的方法是回调式, 包成 Promise
function call(method, ...args) {
  return new Promise((resolve) => S.hx[method](...args, resolve));
}

// 通知由主窗口画
function toast(text, isErr = false) { S.hx.notify(text, isErr); }

function uiPref(key, fallback) {
  const ui = (S.cfg && S.cfg.ui) || {};
  return ui[key] === undefined ? fallback : ui[key];
}

// ---------- 报给主窗口的编辑状态 ----------
// 标签只在变了时才报, 光标移动只报行列
function report(extra) {
  const tabs = S.tabs.map((t) => ({ rel: t.rel, name: t.rel.split('/').pop(), dirty: t.dirty, image: !!t.image }));
  const key = JSON.stringify(tabs);
  const msg = Object.assign({ active: S.active ? S.active.rel : '', conflict: !!(S.active && S.active.conflict) }, extra || {});
  if (key !== report.tabs) { report.tabs = key; msg.tabs = tabs; }
  S.hx.report(msg);
}

// ---------- 标签页 ----------
function tabOf(rel) { return S.tabs.find((t) => t.rel === rel); }

// 当前的文档标签; 图片标签不算
function docTab() { return isImageTab(S.active) ? null : S.active; }

function persistTabs() {
  localStorage.setItem('hx.tabs', JSON.stringify(S.tabs.map((t) => t.rel)));
  localStorage.setItem('hx.active', S.active ? S.active.rel : '');
}

function tabsChanged() {
  const image = isImageTab(S.active);
  $('editor').style.visibility = S.active ? 'visible' : 'hidden';
  $('editor').hidden = image;
  $('imageView').hidden = !image;
  document.body.classList.toggle('image-tab', image);
  persistTabs();
  report();
}

async function openDoc(rel, line, column) {
  let t = tabOf(rel);
  if (!t) {
    const r = await call('read', rel);
    if (r.error) { toast(r.error, true); return; }
    if (r.image) {
      S.tabs.push(t = imageTab(rel, r));
      activate(t);
      return;
    }
    const lang = rel.endsWith('.mdx') ? 'mdx' : 'markdown';
    const model = S.monaco.editor.createModel(r.text, lang);
    t = { rel, model, mtime: r.mtime, dirUrl: r.dirUrl, dirty: false, view: null, timer: 0 };
    model.onDidChangeContent(() => onEdit(t));
    S.tabs.push(t);
    gitTrack(t);
  }
  activate(t);
  if (t.image) return;
  if (line) {
    S.editor.setPosition({ lineNumber: line, column: column || 1 });
    S.editor.revealLineInCenter(line);
  }
  S.editor.focus();
}

function activate(t) {
  if (docTab() && S.active !== t) S.active.view = S.editor.saveViewState();
  S.active = t;
  if (t.image) {
    S.editor.setModel(null);
    tabsChanged();
    report({ line: 0, words: -1 });
    showImage(t);
    return;
  }
  S.editor.setModel(t.model);
  if (t.view) S.editor.restoreViewState(t.view);
  const p = S.editor.getPosition() || { lineNumber: 1, column: 1 };
  report({ image: '', line: p.lineNumber, column: p.column });
  tabsChanged();
  updateWords();
  renderPreview(true);
  window.dispatchEvent(new CustomEvent('hx-active'));
}

async function closeTab(t) {
  if (t.dirty) await save(t);
  const i = S.tabs.indexOf(t);
  S.tabs.splice(i, 1);
  if (t.model) t.model.dispose();
  if (S.active === t) {
    S.active = null;
    const next = S.tabs[Math.min(i, S.tabs.length - 1)];
    if (next) activate(next); else { S.editor.setModel(null); tabsChanged(); updateWords(); renderPreview(true); }
  } else tabsChanged();
}

// ---------- 保存 ----------
function onEdit(t) {
  if (t.reloading) return;
  const first = !t.dirty;
  t.dirty = true;
  if (first) report({ saved: '未保存' });
  clearTimeout(t.timer);
  t.timer = setTimeout(() => save(t), uiPref('autosaveMs', 800));
  if (t === S.active) { updateWords(); renderPreview(false); }
}

async function save(t, force = false) {
  if (t.image) return;
  clearTimeout(t.timer);
  if (!t.dirty && !force) return;
  const r = await call('write', t.rel, t.model.getValue(), force ? 0 : t.mtime);
  if (r.conflict) {
    t.conflict = true;
    report({ saved: '外部有改动, 未保存' });
    return;
  }
  if (r.error) { toast('保存失败: ' + r.error, true); return; }
  t.mtime = r.mtime;
  t.dirty = false;
  t.conflict = false;
  report({ saved: '已保存 ' + new Date().toLocaleTimeString('zh-CN', { hour12: false }) });
}

async function reloadFromDisk(t) {
  const r = await call('read', t.rel);
  if (r.error) return;
  if (t.image) {
    Object.assign(t, imageTab(t.rel, r), { zoom: t.zoom });
    if (t === S.active) showImage(t);
    return;
  }
  t.reloading = true;
  t.model.pushEditOperations([], [{ range: t.model.getFullModelRange(), text: r.text }], () => null);
  t.reloading = false;
  t.mtime = r.mtime;
  t.dirty = false;
  t.conflict = false;
  if (t === S.active) { renderPreview(false); updateWords(); }
  report();
}

// 回到窗口时看外部 (VSCode, git) 有没有改过打开的文件
async function checkExternal() {
  for (const t of S.tabs) {
    const s = await call('stat', t.rel);
    if (!s.exists || s.mtime === t.mtime) continue;
    if (t.dirty) { t.conflict = true; report(); } else await reloadFromDisk(t);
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
  report({ words: docTab() ? countWords(S.active.model.getValue()) : -1 });
}

// ---------- 预览 ----------
// 文章交给本机的渲染进程 (博客自己的 Docusaurus 流水线), 编好的 HTML 从 previewEvent 回来再交给预览页
function previewWin() { return $('previewFrame').contentWindow; }

function renderPreview(jump) {
  if (document.body.classList.contains('no-preview')) return;
  clearTimeout(renderPreview.timer);
  renderPreview.timer = setTimeout(() => {
    const t = S.active;
    if (!t) { previewWin().postMessage({ type: 'empty' }, '*'); return; }
    if (t.image) return;
    if (jump && S.editor) S.previewLine = topLine();
    S.previewBase = t.dirUrl;
    if (!S.previewShown) previewWin().postMessage({ type: 'status', text: '正在用博客的 Docusaurus 渲染...', uiFont: S.info && S.info.uiFont }, '*');
    S.hx.renderPreview(t.rel, t.model.getValue());
  }, jump ? 0 : 120);
}

function onPreviewEvent(m) {
  const w = previewWin();
  if (m.type === 'css') {
    S.previewCss = m.css;
    w.postMessage({ type: 'css', css: m.css }, '*');
  } else if (m.type === 'html') {
    if (!S.active || m.rel !== S.active.rel) return;
    S.previewShown = true;
    w.postMessage({ type: 'html', html: m.html, base: S.previewBase, line: S.previewLine || 0 }, '*');
    S.previewLine = 0;
  } else if (m.type === 'error' || m.type === 'fatal') {
    w.postMessage({ type: 'error', error: m.error }, '*');
  } else if (m.type === 'cssError' && !(S.previewCss || []).length) {
    w.postMessage({ type: 'status', text: '取不到博客的样式表: ' + m.error }, '*');
  }
}

function topLine() {
  const r = S.editor.getVisibleRanges();
  return r.length ? r[0].startLineNumber : 1;
}

window.addEventListener('message', (e) => {
  const m = e.data || {};
  if (m.type === 'ready') {
    S.previewShown = false;
    if (S.previewCss) previewWin().postMessage({ type: 'css', css: S.previewCss }, '*');
    if (S.hx) renderPreview(true);
  }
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
  const t = docTab();
  if (!t) return;
  const links = [];
  let cursor = -1;
  for (const f of files) {
    const ext = (f.name.split('.').pop() || f.type.split('/')[1] || 'png').replace('jpeg', 'jpg');
    const r = await call('saveAsset', t.rel, await readBase64(f), ext, f.name || 'image');
    if (r.error) { toast(r.error, true); return; }
    if (!links.length && r.cursor >= 0) cursor = r.cursor;
    links.push(r.link);
  }
  const sel = S.editor.getSelection();
  const at = t.model.getOffsetAt(sel.getStartPosition());
  S.editor.executeEdits('hx-image', [{ range: sel, text: links.join('\n'), forceMoveMarkers: true }]);
  // 光标停在第一张图的描述处, 接着就能写
  if (cursor >= 0) S.editor.setPosition(t.model.getPositionAt(at + cursor));
  S.editor.focus();
  toast('已保存 ' + links.length + ' 张图片');
}

// 挂在编辑器外层的捕获阶段: Monaco 在编辑器容器上先拦下 paste 并停止传播
function wireImages() {
  const el = $('center');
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

// ---------- 配置 ----------
function snippetSuggestOption() {
  return uiPref('snippetSuggest', true) ? { other: 'on', comments: 'off', strings: 'off' } : false;
}

// 本程序的默认值叠上 VSCode 的编辑器设置 (开了沿用时), 再加写作编辑器自己定的
async function editorOptions() {
  const lang = docTab() && S.active.rel.endsWith('.mdx') ? 'mdx' : 'markdown';
  const o = await call('editorOptions', lang);
  return Object.assign(o, { quickSuggestions: snippetSuggestOption() });
}

// 布局 (分隔条, 播放器形态) 以外的配置
function cfgKey(cfg) {
  return JSON.stringify(Object.assign({}, cfg, { ui: Object.assign({}, cfg.ui, { layout: null }) }));
}

// 配置变了时 fromConfig 为真: 只拖了分隔条或切了播放器就不重新渲染预览; 回到窗口时的刷新总是重渲染
async function refreshInfo(fromConfig) {
  const before = S.cfg && cfgKey(S.cfg);
  S.info = await call('info');
  S.cfg = await call('config');
  document.documentElement.style.setProperty('--hx-ui-font', JSON.stringify(S.info.uiFont || 'sans-serif'));
  applySplit();
  if (fromConfig && before === cfgKey(S.cfg)) return;
  if (S.editor) {
    S.editor.updateOptions(await editorOptions());
    if (Snip.key) loadSnippets();
  }
  renderPreview(true);
}

// ---------- 启动 ----------
async function boot(monaco) {
  S.monaco = monaco;
  S.hx.previewEvent.connect(onPreviewEvent);
  defineTheme(monaco);
  registerMdx(monaco);
  const theme = await applyEditorTheme(monaco);
  S.info = await call('info');
  S.cfg = await call('config');
  document.documentElement.style.setProperty('--hx-ui-font', JSON.stringify(S.info.uiFont || 'sans-serif'));
  applySplit();
  S.editor = monaco.editor.create($('editor'), Object.assign({
    model: null,
    theme,
    automaticLayout: true,
    minimap: { enabled: false },
    renderWhitespace: 'none',
    unicodeHighlight: { ambiguousCharacters: false, invisibleCharacters: false },
    padding: { top: 14, bottom: 14 },
    smoothScrolling: true,
    scrollBeyondLastLine: true,
    // 与主窗口的滚动条一样: 细, 圆, 不滚动时淡出
    scrollbar: { verticalScrollbarSize: 10, horizontalScrollbarSize: 10, useShadows: false, verticalSliderSize: 6, horizontalSliderSize: 6 },
    overviewRulerLanes: 0,
    hideCursorInOverviewRuler: true,
    overviewRulerBorder: false,
    // 只有 snippets 提供补全, 不收正文里的词; 输入前缀时弹出, Tab / Enter 展开
    wordBasedSuggestions: 'off',
    suggest: { showWords: false },
    occurrencesHighlight: 'off',
    // 右键用主窗口的菜单 (WebEngineView 自带的剪切, 复制, 粘贴)
    contextmenu: false,
  }, await editorOptions()));
  S.editor.onDidScrollChange(() => {
    if (Date.now() <= S.syncLock) return;
    S.syncLock = Date.now() + 150;
    previewWin().postMessage({ type: 'scroll', line: topLine() }, '*');
  });
  S.editor.onDidChangeCursorPosition((e) => report({ line: e.position.lineNumber, column: e.position.column }));
  S.editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyS, () => S.active && save(S.active, false));
  S.editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyW, () => S.active && closeTab(S.active));
  wireImages();
  wireImageView();
  wireImageLinks(monaco);
  registerSnippets(monaco);
  wireCommands(monaco);
  window.addEventListener('beforeunload', () => S.tabs.forEach((t) => t.dirty && save(t)));
  start();
}

async function start() {
  const saved = JSON.parse(localStorage.getItem('hx.tabs') || '[]');
  for (const rel of saved) {
    const s = await call('stat', rel);
    if (s.exists) await openDoc(rel);
  }
  const act = localStorage.getItem('hx.active');
  if (act && tabOf(act)) activate(tabOf(act));
  tabsChanged();
  S.hx.request.connect((req) => onRequest(req));
  S.hx.configChanged.connect(() => refreshInfo(true));
  S.hx.lookChanged.connect(() => applyEditorTheme(S.monaco));
  S.hx.exactChanged.connect(onExact);
  wireGit();
  for (const req of await call('takePending')) onRequest(req);
  report({ ready: true });
  window.__hxReady = true;
}

new QWebChannel(qt.webChannelTransport, (ch) => {
  S.hx = ch.objects.hx;
  // Worker 从 file:// 起不来, 直接让 Monaco 在主线程跑; Markdown 不需要语言服务, 足够
  window.MonacoEnvironment = { getWorker() { throw new Error('no workers from file://'); } };
  require.config({ paths: { vs: 'vendor/monaco/vs' } });
  require(['vs/nls.messages.zh-cn'], () => require(['vs/editor/editor.main'], () => boot(window.monaco)));
});
