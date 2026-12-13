// 写作编辑器 snippets 的纯逻辑: node --test tests/snippets.test.mjs
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { test } from 'node:test';

const root = new URL('../', import.meta.url);
const core = createRequire(import.meta.url)(new URL('src/write/web/snippet_core.js', root).pathname);

// 与用户 VSCode 的 markdown.json 同样的写法: 注释, 数组 body, 末尾多余逗号
const vscodeMarkdown = `{
	// Place your snippets for markdown here. "prefix": "not/a/comment"
	"HXLoliHubBlog模版": {
		"prefix": "mdBlogBegin",
		"body": [
			"---",
			"authors: Heng_Xin",
			"title: \${1:\${TM_FILENAME_BASE}}",
			"date: \${CURRENT_YEAR}-\${CURRENT_MONTH}-\${CURRENT_DATE} \${CURRENT_HOUR}:\${CURRENT_MINUTE}:\${CURRENT_SECOND}",
			"tags:",
			"    - \${2:标签}",
			"---",
			"",
			"\${3:简介}",
			"",
			"<!-- truncate -->",
		],
		"description": "HXLoliHub Blog模版"
	},
	"HX时间时间": {
		"prefix": "mdTime",
		"body": "\${1:HX_\${CURRENT_YEAR}-\${CURRENT_MONTH}-\${CURRENT_DATE}_\${CURRENT_HOUR}-\${CURRENT_MINUTE}-\${CURRENT_SECOND}}",
		"description": "时间模板 Blog模版"
	}
}`;

const ctx = {
  now: new Date(2026, 11, 3, 9, 5, 7),
  filePath: '/home/hx/blog/blog/2026/12/03/01_日报.md',
  repo: '/home/hx/blog',
  lang: 'markdown',
  line: '  mdTime',
  lineIndex: 4,
  clipboard: 'a$b}c',
};
const vars = core.variables(ctx);
const expand = (body) => core.resolveBody(body, vars);

const blogBegin = [
  '---',
  'authors: Heng_Xin',
  'title: ${1:01_日报}',
  'date: 2026-12-03 09:05:07',
  'tags:',
  '    - ${2:标签}',
  '---',
  '',
  '${3:简介}',
  '',
  '<!-- truncate -->',
].join('\n');

test('reads VSCode markdown.json with comments and trailing commas', () => {
  const list = core.parseSnippetFile({ source: 'vscode', scope: 'markdown', text: vscodeMarkdown });
  assert.deepEqual(list.map((s) => s.prefixes[0]), ['mdBlogBegin', 'mdTime']);
  assert.equal(expand(list[0].body), blogBegin);
  assert.equal(expand(list[1].body), '${1:HX_2026-12-03_09-05-07}');
});

test('built-in HXLoLi snippets match the VSCode ones', () => {
  const cpp = readFileSync(new URL('src/write/snippets.cpp', root), 'utf8');
  const text = /R"json\(([\s\S]*?)\)json"/.exec(cpp)[1];
  const { items, errors } = core.collect([{ source: 'builtin', text }], 'markdown');
  assert.deepEqual(errors, []);
  const by = Object.fromEntries(items.map((i) => [i.prefix, expand(i.body)]));
  assert.equal(by.mdBlogBegin, blogBegin);
  assert.equal(by.mdTime, '${1:HX_2026-12-03_09-05-07}');
  assert.equal(core.collect([{ source: 'builtin', text }], 'mdx').items.length, 2);
});

test('prefix arrays, scopes and source priority', () => {
  const own = { source: 'profile', text: '{"mine": {"prefix": ["mdTime", "t2"], "body": "own"}}' };
  const global = { source: 'vscode', text: `{
    "cpp": {"scope": "cpp", "prefix": "hlinit", "body": "x"},
    "all": {"prefix": "anywhere", "body": "y"},
    "md": {"scope": "markdown, yaml", "prefix": "mdonly", "body": "z"},
    "broken": {"prefix": "nobody"}
  }` };
  const lang = { source: 'vscode', scope: 'markdown', text: vscodeMarkdown };
  const { items } = core.collect([own, global, lang], 'markdown');
  assert.deepEqual(items.map((i) => i.prefix).sort(), ['anywhere', 'mdBlogBegin', 'mdTime', 'mdonly', 't2']);
  assert.equal(items.find((i) => i.prefix === 'mdTime').body, 'own');
  // mdx 也用 markdown 的
  assert.ok(core.collect([lang], 'mdx').items.length === 2);
  assert.equal(core.collect([lang], 'yaml').items.length, 0);
});

test('raw tabs inside strings are accepted like VSCode', () => {
  const { items, errors } = core.collect([{ source: 'v', text: '{"a": {"prefix": "p", "body": ["x\ty"],}}' }], 'markdown');
  assert.deepEqual(errors, []);
  assert.equal(items[0].body, 'x\ty');
});

test('a broken file is reported, others still load', () => {
  const r = core.collect([{ source: 'vscode', path: '/x/bad.code-snippets', text: '{ nope' }, { source: 'b', text: vscodeMarkdown }], 'markdown');
  assert.equal(r.items.length, 2);
  assert.match(r.errors[0], /^\/x\/bad\.code-snippets: /);
});

test('file and workspace variables', () => {
  assert.equal(expand('$TM_FILENAME|${TM_FILENAME_BASE}|$TM_DIRECTORY|${TM_DIRECTORY_BASE}'),
    '01_日报.md|01_日报|/home/hx/blog/blog/2026/12/03|03');
  assert.equal(expand('$TM_FILEPATH $RELATIVE_FILEPATH $WORKSPACE_NAME $WORKSPACE_FOLDER'),
    '/home/hx/blog/blog/2026/12/03/01_日报.md blog/2026/12/03/01_日报.md blog /home/hx/blog');
  assert.equal(expand('$TM_LINE_INDEX/$TM_LINE_NUMBER [$TM_CURRENT_LINE]'), '4/5 [  mdTime]');
});

test('time variables', () => {
  assert.equal(expand('$CURRENT_YEAR_SHORT $CURRENT_MONTH_NAME $CURRENT_MONTH_NAME_SHORT $CURRENT_DAY_NAME $CURRENT_DAY_NAME_SHORT'),
    '26 December Dec Thursday Thu');
  assert.equal(expand('$CURRENT_SECONDS_UNIX'), String(Math.floor(ctx.now.getTime() / 1000)));
  assert.match(expand('$CURRENT_TIMEZONE_OFFSET'), /^[+-]\d\d:\d\d$/);
});

test('random, uuid, clipboard and comments', () => {
  assert.match(expand('$RANDOM'), /^\d{6}$/);
  assert.match(expand('$RANDOM_HEX'), /^[0-9a-f]{6}$/);
  assert.match(expand('$UUID'), /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/);
  // 值里的 $ } \ 要转义, 不然会被当成 snippet 语法
  assert.equal(expand('${CLIPBOARD}'), 'a\\$b\\}c');
  assert.equal(expand('$BLOCK_COMMENT_START x $BLOCK_COMMENT_END|$LINE_COMMENT|'), '<!-- x -->||');
});

test('tab stops, choices, escapes and unknown variables pass through to Monaco', () => {
  const body = '$1 ${2} ${3|a,b\\,c|} \\$TM_FILENAME ${4:a ${5:$TM_FILENAME_BASE} b} ${NOPE} $NOPE2 ${NOPE3:dflt $CURRENT_YEAR} $0';
  assert.equal(expand(body), '$1 ${2} ${3|a,b\\,c|} \\$TM_FILENAME ${4:a ${5:01_日报} b} ${NOPE} $NOPE2 ${NOPE3:dflt 2026} $0');
});

test('variable transforms', () => {
  assert.equal(expand('${TM_FILENAME/(.*)\\.md$/${1:/upcase}/}'), '01_日报');
  assert.equal(expand('${TM_FILENAME_BASE/^(\\d+)_(.*)$/$2-$1/}'), '日报-01');
  assert.equal(expand('${WORKSPACE_NAME/(.)(.*)/${1:/upcase}$2/}'), 'Blog');
  assert.equal(expand('${CURRENT_MONTH_NAME/(.*)/${1:/downcase}/}'), 'december');
  assert.equal(expand('${TM_SELECTED_TEXT/(.+)/${1:+有}${1:-空}/}|${TM_SELECTED_TEXT/^$/${0:?x:y}/}'), '|y');
  assert.equal(core.applyFormat('${1:/pascalcase}/${1:/camelcase}/${1:/capitalize}', [null, 'hello world-x']), 'HelloWorldX/helloWorldX/Hello world-x');
});
