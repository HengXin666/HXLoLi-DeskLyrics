// 编辑器行槽的 Git 改动装饰: 打开文档或 HEAD 变了时取 HEAD 里的版本, 边打字边比; 颜色取 VSCode 主题的 editorGutter.*
'use strict';

const Git = { head: undefined };

// VSCode 的默认值 [dark, light]
const GIT_GUTTER = {
  add: ['editorGutter.addedBackground', '#2EA043', '#48985D'],
  modify: ['editorGutter.modifiedBackground', '#0078D4', '#2090D3'],
  delete: ['editorGutter.deletedBackground', '#F14C4C', '#E51400'],
};

function gitColors() {
  const look = S.hx.look || {};
  const colors = look.colors || {};
  const light = look.type === 'light';
  for (const [k, [key, dark, lite]] of Object.entries(GIT_GUTTER))
    document.documentElement.style.setProperty('--git-' + k, colors[key] || (light ? lite : dark));
}

function gitDecorate(t) {
  clearTimeout(t.gitTimer);
  t.gitTimer = setTimeout(() => {
    if (t.model.isDisposed()) return;
    const changes = t.gitBase == null ? [] : HxGitDiff.changes(t.gitBase, t.model.getValue());
    t.gitDecos = t.model.deltaDecorations(t.gitDecos || [], changes.map((c) => ({
      range: new S.monaco.Range(c.start, 1, c.end, 1),
      options: { isWholeLine: true, linesDecorationsClassName: 'hx-git hx-git-' + c.type },
    })));
  }, 150);
}

async function gitLoadBase(t) {
  const r = await call('gitBase', t.rel);
  t.gitBase = typeof r.text === 'string' ? r.text : null;
  gitDecorate(t);
}

// 新开的标签: 取基准, 之后每次改动 (含从磁盘重载) 重比
function gitTrack(t) {
  t.model.onDidChangeContent(() => gitDecorate(t));
  gitLoadBase(t);
}

function wireGit() {
  gitColors();
  Git.head = (S.hx.git || {}).head;
  S.hx.lookChanged.connect(gitColors);
  // 提交, 切分支时 HEAD 变了, 重取基准
  S.hx.gitChanged.connect(() => {
    const head = (S.hx.git || {}).head;
    if (head === Git.head) return;
    Git.head = head;
    S.tabs.filter((t) => !t.image).forEach(gitLoadBase);
  });
}
