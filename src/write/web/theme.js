// 编辑器配色: 沿用 VSCode 时用它当前的配色主题 (主窗口从扩展目录读出), 否则用与主窗口一致的 hx-dark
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

// Monaco 的 token 名对到 TextMate scope, 前面的优先; .md 是 Markdown 的, 其余给代码块里的语言
const TOKEN_SCOPES = [
  ['keyword.md', ['markup.heading.markdown', 'entity.name.section.markdown', 'markup.heading']],
  ['strong.md', ['markup.bold.markdown', 'markup.bold']],
  ['emphasis.md', ['markup.italic.markdown', 'markup.italic']],
  ['variable.md', ['markup.inline.raw.string.markdown', 'markup.inline.raw.markdown', 'markup.inline.raw']],
  ['variable.source.md', ['markup.fenced_code.block.markdown', 'markup.inline.raw.markdown']],
  ['string.md', ['markup.fenced_code.block.markdown', 'markup.inline.raw.markdown', 'string']],
  ['string.link.md', ['string.other.link.title.markdown', 'string.other.link.description.markdown']],
  ['string.target.md', ['markup.underline.link.markdown', 'markup.underline.link']],
  ['comment.md', ['markup.quote.markdown', 'comment']],
  ['meta.separator.md', ['meta.separator.markdown', 'punctuation.definition.list.markdown']],
  ['keyword', ['keyword']],
  ['keyword.operator', ['keyword.operator']],
  ['operator', ['keyword.operator']],
  ['string', ['string']],
  ['string.escape', ['constant.character.escape']],
  ['regexp', ['string.regexp']],
  ['comment', ['comment']],
  ['number', ['constant.numeric']],
  ['constant', ['constant.language']],
  ['type', ['entity.name.type', 'support.type']],
  ['predefined', ['support.function', 'entity.name.function']],
  ['annotation', ['meta.decorator', 'storage']],
  ['variable', ['variable']],
  ['tag', ['entity.name.tag']],
  ['attribute.name', ['entity.other.attribute-name']],
  ['attribute.value', ['string']],
  ['key', ['support.type.property-name', 'entity.name.tag']],
];

// TextMate 的取色: 每个属性各取最长 (最具体) 的匹配; 只认单个 scope 的选择器, 后代选择器跳过
function scopeStyle(tokenColors, scope) {
  const best = { foreground: [0, null], fontStyle: [0, null] };
  for (const rule of tokenColors) {
    const set = rule.settings || {};
    const sels = Array.isArray(rule.scope) ? rule.scope : String(rule.scope || '').split(',');
    for (const raw of sels) {
      const sel = raw.trim();
      if (!sel || sel.includes(' ') || !(scope === sel || scope.startsWith(sel + '.'))) continue;
      for (const k of ['foreground', 'fontStyle'])
        if (set[k] !== undefined && sel.length >= best[k][0]) best[k] = [sel.length, set[k]];
    }
  }
  return { foreground: best.foreground[1], fontStyle: best.fontStyle[1] };
}

function hex(c) { return typeof c === 'string' && /^#[0-9a-f]{3,8}$/i.test(c) ? c.slice(1) : null; }

function vscodeRules(tokenColors) {
  const rules = [];
  for (const [token, scopes] of TOKEN_SCOPES) {
    const rule = { token };
    for (const s of scopes) {
      const st = scopeStyle(tokenColors, s);
      if (rule.foreground === undefined && hex(st.foreground)) rule.foreground = hex(st.foreground);
      if (rule.fontStyle === undefined && st.fontStyle !== null) rule.fontStyle = st.fontStyle;
    }
    if (token === 'strong.md' && !rule.fontStyle) rule.fontStyle = 'bold';
    if (token === 'emphasis.md' && !rule.fontStyle) rule.fontStyle = 'italic';
    if (rule.foreground !== undefined || rule.fontStyle !== undefined) rules.push(rule);
  }
  return rules;
}

// 定义并换上 VSCode 主题, 返回用的主题名; 没有时回到 hx-dark
async function applyEditorTheme(monaco) {
  const t = await call('editorTheme');
  let name = 'hx-dark';
  if (t && t.colors) {
    const colors = {};
    for (const [k, v] of Object.entries(t.colors)) if (hex(v)) colors[k] = v;
    const base = t.type === 'light' ? 'vs' : t.type === 'hc' ? 'hc-black' : 'vs-dark';
    const fg = hex(colors['editor.foreground']);
    const rules = [{ token: '', ...(fg ? { foreground: fg } : {}) }, ...vscodeRules(t.tokenColors || [])];
    monaco.editor.defineTheme('vscode', { base, inherit: true, rules, colors });
    name = 'vscode';
  }
  monaco.editor.setTheme(name);
  document.documentElement.style.setProperty('--editor-bg', (t && t.colors && t.colors['editor.background']) || '#121212');
  return name;
}
