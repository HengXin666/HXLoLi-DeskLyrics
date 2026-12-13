// 写作编辑器的 snippets (VSCode 格式): 本机给出各来源的原文, 这里注册补全, 并让前缀后按 Tab 直接展开
'use strict';

const Snip = { byLang: {}, key: null, clip: '' };
const SNIP_LANGS = ['markdown', 'mdx'];

async function loadSnippets() {
  const r = await call('snippets');
  const errors = [...(r.errors || [])];
  for (const lang of SNIP_LANGS) {
    const c = HxSnippetCore.collect(r.files || [], lang);
    Snip.byLang[lang] = c.items;
    if (lang === 'markdown') errors.push(...c.errors);
  }
  if (errors.length) toast('snippets 读取失败: ' + errors[0], true, 6000);
  updateSnippetKey();
}

function snippetsOf(model) { return (model && Snip.byLang[model.getLanguageId()]) || []; }

async function snippetVars(model, position, items) {
  if (items.some((it) => it.body.includes('CLIPBOARD'))) Snip.clip = await call('clipboardText');
  const sel = S.editor.getSelection();
  const word = model.getWordAtPosition(position);
  const repo = (S.info && S.info.repo) || '';
  const rel = S.active ? S.active.rel : '';
  return HxSnippetCore.variables({
    now: new Date(),
    filePath: repo && rel ? repo + '/' + rel : rel,
    repo,
    selection: sel && !sel.isEmpty() ? model.getValueInRange(sel) : '',
    line: model.getLineContent(position.lineNumber),
    lineIndex: position.lineNumber - 1,
    word: word ? word.word : '',
    clipboard: Snip.clip,
    lang: model.getLanguageId(),
  });
}

// 光标前的词正好是某个前缀时为真, Tab 才归 snippets 用
function updateSnippetKey() {
  if (!Snip.key) return;
  const model = S.editor.getModel();
  const pos = S.editor.getPosition();
  if (!model || !pos) { Snip.key.set(false); return; }
  const w = model.getWordUntilPosition(pos);
  Snip.key.set(!!w.word && snippetsOf(model).some((it) => it.prefix === w.word));
}

async function expandSnippetAtCursor() {
  const model = S.editor.getModel();
  const pos = S.editor.getPosition();
  const w = model.getWordUntilPosition(pos);
  const it = snippetsOf(model).find((x) => x.prefix === w.word);
  if (!it) return;
  const text = HxSnippetCore.resolveBody(it.body, await snippetVars(model, pos, [it]));
  S.editor.getContribution('snippetController2').insert(text, { overwriteBefore: w.word.length });
}

function registerSnippets(monaco) {
  for (const lang of SNIP_LANGS) {
    monaco.languages.registerCompletionItemProvider(lang, {
      async provideCompletionItems(model, position) {
        const w = model.getWordUntilPosition(position);
        // 只列以已输入的词开头的前缀, 正文里打普通单词不弹框
        const typed = w.word.toLowerCase();
        const items = snippetsOf(model).filter((it) => typed && it.prefix.toLowerCase().startsWith(typed));
        if (!items.length) return { suggestions: [], incomplete: true };
        const vars = await snippetVars(model, position, items);
        const range = new monaco.Range(position.lineNumber, w.startColumn, position.lineNumber, position.column);
        return {
          incomplete: true,
          suggestions: items.map((it) => ({
            label: { label: it.prefix, description: it.name },
            kind: monaco.languages.CompletionItemKind.Snippet,
            detail: it.description || it.name,
            documentation: { value: '```\n' + it.body + '\n```' },
            insertText: HxSnippetCore.resolveBody(it.body, vars),
            insertTextRules: monaco.languages.CompletionItemInsertTextRule.InsertAsSnippet,
            range,
          })),
        };
      },
    });
  }
  Snip.key = S.editor.createContextKey('hxSnippetPrefix', false);
  S.editor.onDidChangeCursorPosition(updateSnippetKey);
  S.editor.onDidChangeModel(updateSnippetKey);
  S.editor.addCommand(monaco.KeyCode.Tab, () => { expandSnippetAtCursor(); },
    'editorTextFocus && hxSnippetPrefix && !suggestWidgetVisible && !inSnippetMode && !editorHasSelection');
  loadSnippets();
}
