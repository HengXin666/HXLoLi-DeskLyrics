// 编辑器网页接主窗口的命令: 主题, MDX 高亮, 预览开关, 精确预览, VSCode, 发布, 专注; 快捷键交回主窗口
'use strict';

// 色值同 src/ui/Theme.qml: 背景, 选区, 行号, 浮层与滚动条都与主窗口一致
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
      'editorLineNumber.foreground': '#ffffff40',
      'editorLineNumber.activeForeground': '#ff88ff',
      'editor.selectionBackground': '#ff88ff3d',
      'editor.inactiveSelectionBackground': '#ff88ff24',
      'editor.selectionHighlightBackground': '#ff88ff1a',
      'editor.lineHighlightBackground': '#ffffff09',
      'editor.lineHighlightBorder': '#00000000',
      'editorCursor.foreground': '#ff88ff',
      'editorIndentGuide.background1': '#ffffff12',
      'editorWhitespace.foreground': '#ffffff1f',
      'editorWidget.background': '#211e26',
      'editorWidget.border': '#ffffff2e',
      'editorSuggestWidget.background': '#211e26',
      'editorSuggestWidget.border': '#ffffff2e',
      'editorSuggestWidget.selectedBackground': '#2e2934',
      'editorSuggestWidget.highlightForeground': '#ff88ff',
      'editorHoverWidget.background': '#211e26',
      'editorHoverWidget.border': '#ffffff2e',
      'input.background': '#ffffff09',
      'input.border': '#ffffff17',
      'inputOption.activeBorder': '#ff88ff',
      'focusBorder': '#ff88ff80',
      'list.hoverBackground': '#2e2934',
      'list.activeSelectionBackground': '#28232d',
      'scrollbar.shadow': '#00000000',
      'scrollbarSlider.background': '#4a4452bf',
      'scrollbarSlider.hoverBackground': '#4a4452bf',
      'scrollbarSlider.activeBackground': '#5a5363bf',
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

// ---------- 预览 ----------
function setPreview(on) {
  document.body.classList.toggle('no-preview', !on);
  if (on) renderPreview(true);
}

function exactOpen() {
  if (!S.active) { toast('先打开一篇文档', true); return; }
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
  if ($('exactFrame').hidden || !S.active) return;
  const url = await call('exactUrl', S.active.rel, S.active.model.getValue());
  call('exactStart', S.active.rel, S.active.model.getValue());
  if ($('exactFrame').src !== url) $('exactFrame').src = url;
});

// ---------- VSCode, 发布 ----------
async function openVscode() {
  if (!S.active) { toast('先打开一篇文档', true); return; }
  await save(S.active);
  const p = S.editor.getPosition() || { lineNumber: 1, column: 1 };
  const err = await call('openInEditor', S.active.rel, p.lineNumber, p.column);
  if (err) toast(err, true); else toast('已在 ' + (S.info.editor || '编辑器') + ' 中打开');
}

async function publish(dryRun) {
  if (!S.active) { toast('先打开一篇文档', true); return; }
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
  // 回到窗口: 外部 (VSCode) 可能改过文件, snippets 或编辑器设置
  refresh: () => { checkExternal(); refreshInfo(); },
};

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
