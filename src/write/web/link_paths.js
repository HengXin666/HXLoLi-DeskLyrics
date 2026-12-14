// Markdown 链接的路径计算: 一行里的链接, 相对文档的目标换成相对仓库的路径, 补全时已输入的目录
'use strict';

(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.HxLinkPaths = factory();
})(this, function () {
  const LINK_RE = /!?\[[^\]\n]*\]\((<[^>\n]+>|[^)\s]+)|<img\b[^>\n]*?\bsrc=["']([^"'\n]+)/g;

  function relDir(rel) {
    const i = rel.lastIndexOf('/');
    return i < 0 ? '' : rel.slice(0, i);
  }

  // 外链, 绝对路径, 锚点, 越出仓库时为 null
  function resolveLink(docRel, target) {
    const raw = target.replace(/^<|>$/g, '');
    if (/^[a-z][\w+.-]*:/i.test(raw) || raw.startsWith('/') || raw.startsWith('#')) return null;
    let path = raw.replace(/[#?].*$/, '');
    try { path = decodeURI(path); } catch (e) { /* 不是合法的百分号编码, 按原样 */ }
    const out = [];
    for (const seg of (relDir(docRel) + '/' + path).split('/')) {
      if (seg === '' || seg === '.') continue;
      if (seg !== '..') out.push(seg);
      else if (!out.length) return null;
      else out.pop();
    }
    return out.join('/');
  }

  // target 是目标, from..end 是整个链接 (列从 1 起, end 不含), at 是目标起点; image 为图片链接或 <img>
  function lineLinks(line) {
    const out = [];
    for (const m of line.matchAll(LINK_RE)) {
      const target = m[1] || m[2];
      const end = m.index + m[0].length + 1;
      out.push({ target, from: m.index + 1, at: end - target.length, end, image: m[0][0] === '!' || !!m[2] });
    }
    return out;
  }

  // 光标前是 `](` 或 <img src=" 加半截路径时: {dir: 已输入的目录相对仓库, typed: 最后一段}; 否则 null
  function completionAt(docRel, before) {
    const m = before.match(/\]\(<?([^)\s>]*)$/) || before.match(/<img\b[^>]*\bsrc=["']([^"']*)$/);
    if (!m) return null;
    const cut = m[1].lastIndexOf('/') + 1;
    const dir = resolveLink(docRel, m[1].slice(0, cut) + '.');
    return dir ? { dir, typed: m[1].slice(cut) } : null;
  }

  return { resolveLink, lineLinks, completionAt };
});
