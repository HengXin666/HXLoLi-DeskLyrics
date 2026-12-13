// 写作编辑器行槽的 Git 改动: node --test tests/git_diff.test.mjs
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { test } from 'node:test';

const root = new URL('../', import.meta.url);
const { changes } = createRequire(import.meta.url)(new URL('src/write/web/git_diff.js', root).pathname);

const base = ['# 标题', '', '第一段', '第二段', '第三段', ''].join('\n');

test('没有改动时没有装饰', () => {
  assert.deepEqual(changes(base, base), []);
  assert.deepEqual(changes(base, base.replace(/\n/g, '\r\n')), []);
});

test('新增与修改各自成段', () => {
  const now = ['# 标题', '新的一行', '', '第一段改了', '第三段', ''].join('\n');
  assert.deepEqual(changes(base, now), [
    { type: 'add', start: 2, end: 2 },
    { type: 'modify', start: 4, end: 4 },
  ]);
});

test('乱序改动与 LCS 一致', () => {
  const a = 'a\nb\nc\na\nb\nb\na\n', b = 'c\nb\na\nb\na\nc\n';
  const got = changes(a, b);
  const added = got.filter((c) => c.type !== 'delete').reduce((n, c) => n + c.end - c.start + 1, 0);
  assert.ok(added <= 3, JSON.stringify(got));
});

test('在开头删行标在第 1 行', () => {
  assert.deepEqual(changes('a\nb\nc\n', 'b\nc\n'), [{ type: 'delete', start: 1, end: 1 }]);
});

test('删掉中间几行标在上面一行', () => {
  assert.deepEqual(changes('a\nb\nc\nd\n', 'a\nd\n'), [{ type: 'delete', start: 1, end: 1 }]);
});

test('末尾追加是新增', () => {
  assert.deepEqual(changes('a\nb\n', 'a\nb\nc\nd\n'), [{ type: 'add', start: 3, end: 4 }]);
});

test('整篇都是新的时算作修改', () => {
  assert.deepEqual(changes('a\nb\n', 'x\ny\nz\n'), [{ type: 'modify', start: 1, end: 3 }]);
});

test('大文件里改一行很快', () => {
  const big = Array.from({ length: 20000 }, (_, i) => 'line ' + i).join('\n');
  const edited = big.replace('line 10000', 'changed');
  const t = Date.now();
  assert.deepEqual(changes(big, edited), [{ type: 'modify', start: 10001, end: 10001 }]);
  assert.ok(Date.now() - t < 200);
});
