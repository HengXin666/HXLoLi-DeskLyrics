// 编辑器里的链接, 同 VSCode 的 Markdown: 悬停图片链接看图与尺寸, Ctrl+单击打开 (图片开图片标签), `](` 里补全路径
'use strict';

const IMG_EXT = /\.(png|jpe?g|gif|webp|svg|avif|bmp|ico)$/i;
// Monaco 的悬停框最高 250px, 图, 尺寸与 Ctrl+单击提示要放得下
const HOVER_BOX = { w: 320, h: 150 };

const { resolveLink, lineLinks, completionAt } = HxLinkPaths;

function tabOfModel(model) { return S.tabs.find((t) => t.model === model); }

function imgHtml(url, w, h) {
  const z = w && h ? Math.min(1, HOVER_BOX.w / w, HOVER_BOX.h / h) : 0;
  const size = z ? ` width="${Math.round(w * z)}" height="${Math.round(h * z)}"` : ` width="${HOVER_BOX.h}"`;
  return `<img src="${url.replace(/"/g, '%22')}"${size}>`;
}

function sizeLine(i) { return (i.width ? i.width + ' × ' + i.height + ' · ' : '') + imageSize(i.bytes); }

async function imageContents(rel) {
  const i = await call('imageInfo', rel);
  if (i.error) return { value: '找不到图片 `' + rel + '`' };
  return { value: imgHtml(i.url + '?v=' + i.mtime, i.width, i.height) + '\n\n' + sizeLine(i), supportHtml: true };
}

async function provideHover(model, pos) {
  const t = tabOfModel(model);
  if (!t) return null;
  const hit = lineLinks(model.getLineContent(pos.lineNumber)).find((l) => pos.column >= l.from && pos.column < l.end);
  if (!hit || !hit.image) return null;
  const range = new S.monaco.Range(pos.lineNumber, hit.from, pos.lineNumber, hit.end);
  if (/^https?:/i.test(hit.target)) return { range, contents: [{ value: imgHtml(hit.target, 0, 0), supportHtml: true }] };
  const rel = resolveLink(t.rel, hit.target);
  return rel && IMG_EXT.test(rel) ? { range, contents: [await imageContents(rel)] } : null;
}

// 本地链接给成 hx-open: 地址, 由 openLink 打开; http 链接 Monaco 自己识别
function provideLinks(model) {
  const t = tabOfModel(model);
  const links = [];
  if (!t) return { links };
  for (let n = 1; n <= model.getLineCount(); ++n) {
    for (const l of lineLinks(model.getLineContent(n))) {
      const rel = resolveLink(t.rel, l.target);
      if (!rel) continue;
      const range = new S.monaco.Range(n, l.at, n, l.end);
      links.push({ range, url: 'hx-open:' + encodeURIComponent(rel), tooltip: IMG_EXT.test(rel) ? '打开图片' : '打开' });
    }
  }
  return { links };
}

async function openLink(uri) {
  if (uri.scheme === 'http' || uri.scheme === 'https') {
    S.hx.openUrl(uri.toString(true));
    return true;
  }
  if (uri.scheme !== 'hx-open') return false;
  const rel = decodeURIComponent(uri.toString(true).slice('hx-open:'.length));
  const s = await call('stat', rel);
  if (!s.exists) toast('找不到 ' + rel, true); else openDoc(rel);
  return true;
}

// `](` 或 <img src=" 之后: 列出已输入的目录里的文件夹, 图片与文档; 图片项展开时带预览
async function provideCompletion(model, pos) {
  const t = tabOfModel(model);
  const at = t && completionAt(t.rel, model.getLineContent(pos.lineNumber).slice(0, pos.column - 1));
  if (!at) return { suggestions: [] };
  const K = S.monaco.languages.CompletionItemKind;
  const range = new S.monaco.Range(pos.lineNumber, pos.column - at.typed.length, pos.lineNumber, pos.column);
  const entries = (await call('list', at.dir)).filter((e) => e.rel !== t.rel);
  const suggestions = entries.map((e) => {
    const image = !e.dir && IMG_EXT.test(e.name);
    return {
      label: e.name + (e.dir ? '/' : ''),
      kind: e.dir ? K.Folder : image ? K.File : K.Reference,
      insertText: e.name.replace(/ /g, '%20') + (e.dir ? '/' : ''),
      range,
      sortText: (image ? '0' : e.dir ? '1' : '2') + e.name,
      command: e.dir ? { id: 'editor.action.triggerSuggest', title: '' } : undefined,
      hxImage: image ? e.rel : '',
    };
  });
  return { suggestions };
}

async function resolveCompletion(item) {
  if (!item.hxImage) return item;
  item.documentation = await imageContents(item.hxImage);
  return item;
}

function wireImageLinks(monaco) {
  for (const lang of ['markdown', 'mdx']) {
    monaco.languages.registerHoverProvider(lang, { provideHover });
    monaco.languages.registerLinkProvider(lang, { provideLinks });
    monaco.languages.registerCompletionItemProvider(lang, {
      triggerCharacters: ['(', '/', '"', "'"],
      provideCompletionItems: provideCompletion,
      resolveCompletionItem: resolveCompletion,
    });
  }
  monaco.editor.registerLinkOpener({ open: openLink });
}
