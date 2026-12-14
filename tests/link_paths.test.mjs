// 写作编辑器的链接路径: node --test tests/link_paths.test.mjs
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { test } from 'node:test';

const root = new URL('../', import.meta.url);
const { resolveLink, lineLinks, completionAt } = createRequire(import.meta.url)(
  new URL('src/write/web/link_paths.js', root).pathname);

const doc = 'blog/2026/12/14/01_日报.md';

test('相对文档的目标换成相对仓库', () => {
  assert.equal(resolveLink(doc, 'HX_a.png'), 'blog/2026/12/14/HX_a.png');
  assert.equal(resolveLink(doc, './HX_a.png#x'), 'blog/2026/12/14/HX_a.png');
  assert.equal(resolveLink(doc, '<../a b.png>'), 'blog/2026/12/a b.png');
  assert.equal(resolveLink(doc, '../a%20b.png'), 'blog/2026/12/a b.png');
  assert.equal(resolveLink(doc, 'https://e.com/a.png'), null);
  assert.equal(resolveLink(doc, '/img/a.png'), null);
  assert.equal(resolveLink(doc, '#top'), null);
  assert.equal(resolveLink('a.md', '../x.png'), null);
});

test('一行里的图片, 链接与 img', () => {
  const line = '|![图 ##w700##](HX_a.png)| [文](b.md) <img src="c.png" width="9">';
  assert.deepEqual(lineLinks(line).map((l) => [l.target, l.image, line.slice(l.at - 1, l.end - 1)]), [
    ['HX_a.png', true, 'HX_a.png'],
    ['b.md', false, 'b.md'],
    ['c.png', true, 'c.png'],
  ]);
  const first = lineLinks(line)[0];
  assert.equal(line.slice(first.from - 1, first.end), '![图 ##w700##](HX_a.png)');
});

test('补全只在链接目标里', () => {
  assert.deepEqual(completionAt(doc, '![图 ##w700##]('), { dir: 'blog/2026/12/14', typed: '' });
  assert.deepEqual(completionAt(doc, '![](../HX'), { dir: 'blog/2026/12', typed: 'HX' });
  assert.deepEqual(completionAt(doc, '<img src="./sub/a'), { dir: 'blog/2026/12/14/sub', typed: 'a' });
  assert.equal(completionAt(doc, '普通的 (括号'), null);
  assert.equal(completionAt(doc, '![](https://x/'), null);
});
