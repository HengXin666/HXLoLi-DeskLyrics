// 编辑器网页接主窗口的命令: MDX 高亮, 预览开关, 精确预览, VSCode, 发布, 专注; 快捷键交回主窗口
'use strict';

// MDX: Markdown 之上加 import/export 行与 JSX 组件标签
function registerMdx(monaco) {
  monaco.languages.register({ id: 'mdx', extensions: ['.mdx'] });
  require(['vs/basic-languages/markdown/markdown'], ({ conf, language }) => {
    const root = [[/^(import|export)\b.*$/, 'keyword'], [/<\/?[A-Z][\w.]*/, 'tag'], ...language.tokenizer.root];
    monaco.languages.setMonarchTokensProvider('mdx', { ...language, tokenizer: { ...language.tokenizer, root } });
    monaco.languages.setLanguageConfiguration('mdx', conf);
  });
}

// ---------- 预览 ----------
function setPreview(on) {
  document.body.classList.toggle('no-preview', !on);
  if (on) renderPreview(true);
}

function exactOpen() {
  if (!docTab()) { toast('先打开一篇文档', true); return; }
  setPreview(true);
  $('previewFrame').hidden = true;
  $('exactFrame').hidden = false;
  call('exactStart', S.active.rel, S.active.model.getValue());
}

function exactClose() {
  call('exactStop');
  $('exactFrame').hidden = true;
  $('exactFrame').src = 'about:blank';
  $('previewFrame').hidden = false;
  renderPreview(true);
}

function onExact(st) {
  if ($('exactFrame').hidden) return;
  if (st.phase === 'ready' && $('exactFrame').src !== st.url) $('exactFrame').src = st.url;
}

// 切换文档时精确预览跟着走
window.addEventListener('hx-active', async () => {
  if ($('exactFrame').hidden || !docTab()) return;
  const url = await call('exactUrl', S.active.rel, S.active.model.getValue());
  call('exactStart', S.active.rel, S.active.model.getValue());
  if ($('exactFrame').src !== url) $('exactFrame').src = url;
});

// ---------- VSCode, 发布 ----------
async function openVscode() {
  if (!docTab()) { toast('先打开一篇文档', true); return; }
  await save(S.active);
  const p = S.editor.getPosition() || { lineNumber: 1, column: 1 };
  const err = await call('openInEditor', S.active.rel, p.lineNumber, p.column);
  if (err) toast(err, true); else toast('已在 ' + (S.info.editor || '编辑器') + ' 中打开');
}

async function publish(dryRun) {
  if (!docTab()) { toast('先打开一篇文档', true); return; }
  await save(S.active);
  call('publish', S.active.rel, dryRun);
}

// ---------- 主窗口发来的命令 ----------
const handlers = {
  open: (r) => openDoc(r.rel, r.line, r.column),
  activate: (r) => tabOf(r.rel) && activate(tabOf(r.rel)),
  close: (r) => tabOf(r.rel) && closeTab(tabOf(r.rel)),
  reload: () => S.active && reloadFromDisk(S.active),
  overwrite: () => S.active && save(S.active, true),
  save: () => S.active && save(S.active),
  preview: (r) => setPreview(r.on),
  exact: (r) => (r.on ? exactOpen() : exactClose()),
  vscode: openVscode,
  publish: (r) => publish(!!r.dryRun),
  focus: (r) => { S.focusKey && S.focusKey.set(!!r.on); S.editor.focus(); },
  editor: () => S.editor && S.editor.focus(),
  // 文件树里改名或删了: 标签跟着走, 删掉的不再保存
  moved: (r) => moveTabs(r.from, r.to),
  removed: (r) => dropTabs(r.rel),
  // 回到窗口: 外部 (VSCode) 可能改过文件, snippets 或编辑器设置
  refresh: () => { checkExternal(); refreshInfo(); },
};

// rel 是 from 本身或在 from 目录下
function under(rel, from) { return rel === from || rel.startsWith(from + '/'); }

function moveTabs(from, to) {
  for (const t of S.tabs.filter((x) => under(x.rel, from))) {
    t.rel = to + t.rel.slice(from.length);
    if (t.image) reloadFromDisk(t); else gitLoadBase(t);
  }
  tabsChanged();
}

function dropTabs(rel) {
  for (const t of S.tabs.filter((x) => under(x.rel, rel))) {
    clearTimeout(t.timer);
    t.dirty = false;
    closeTab(t);
  }
}

function onRequest(r) {
  const fn = handlers[r.type];
  if (fn) fn(r); else if (r.type === 'error') toast(r.text, true);
}

// ---------- 快捷键: 编辑器有焦点时键盘先到这里, 交给主窗口处理 ----------
const keys = {
  'ctrl+alt+d': 'daily',
  'ctrl+alt+n': 'new',
  'ctrl+alt+o': 'vscode',
  'ctrl+alt+p': 'publish',
  'ctrl+b': 'tree',
  'ctrl+shift+v': 'preview',
  'f11': 'focus',
};

function wireCommands(monaco) {
  window.addEventListener('keydown', (e) => {
    const k = (e.ctrlKey ? 'ctrl+' : '') + (e.altKey ? 'alt+' : '') + (e.shiftKey ? 'shift+' : '') + e.key.toLowerCase();
    if (!keys[k]) return;
    e.preventDefault();
    e.stopPropagation();
    S.hx.shortcut(keys[k]);
  }, true);
  // 专注模式下 Esc 退出, 补全框, 查找框, snippet 占位开着时 Esc 照旧归编辑器
  S.focusKey = S.editor.createContextKey('hxFocus', false);
  S.editor.addCommand(monaco.KeyCode.Escape, () => S.hx.shortcut('escape'),
    'hxFocus && !suggestWidgetVisible && !findWidgetVisible && !inSnippetMode && !parameterHintsVisible');
}
