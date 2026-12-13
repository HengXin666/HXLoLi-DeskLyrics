// 编辑器行槽的 Git 改动: 当前文本对 HEAD 按行比 (Myers), 得出新增, 修改, 删除的行段, 同 VSCode 的 quick diff
'use strict';

(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.HxGitDiff = factory();
})(this, function () {
  // 编辑距离超过它就不细比, 把中间整段算作修改
  const MAX_D = 2000;

  function lines(text) {
    const a = text.split(/\r?\n/);
    if (a.length > 1 && a[a.length - 1] === '') a.pop();
    return a;
  }

  // Myers O(ND): 返回旧, 新两边相等的行对 [[i, j], ...]; 超过 MAX_D 时返回 null
  function matches(a, b) {
    const n = a.length, m = b.length, max = n + m, off = max + 1;
    const v = new Int32Array(2 * max + 3);
    const trace = [];
    for (let d = 0; d <= max; ++d) {
      if (d > MAX_D) return null;
      trace.push(v.slice(off - d, off + d + 1)); // 上一轮的 v, 只留 [-d, d]
      for (let k = -d; k <= d; k += 2) {
        let x = k === -d || (k !== d && v[off + k - 1] < v[off + k + 1]) ? v[off + k + 1] : v[off + k - 1] + 1;
        let y = x - k;
        while (x < n && y < m && a[x] === b[y]) { ++x; ++y; }
        v[off + k] = x;
        if (x >= n && y >= m) return backtrack(trace, a, b, d);
      }
    }
    return [];
  }

  function backtrack(trace, a, b, dEnd) {
    const out = [];
    let x = a.length, y = b.length;
    for (let d = dEnd; d > 0; --d) {
      const v = trace[d], at = (k) => v[k + d], k = x - y;
      const down = k === -d || (k !== d && at(k - 1) < at(k + 1));
      const pk = down ? k + 1 : k - 1;
      const px = at(pk), py = px - pk;
      while (x > px && y > py) out.push([--x, --y]);
      x = px; y = py;
    }
    while (x > 0 && y > 0) out.push([--x, --y]);
    return out.reverse();
  }

  // [{type: add|modify|delete, start, end}], 行号从 1 起, 指新文本; delete 的 start = end = 删除处上面一行 (至少 1)
  function changes(baseText, text) {
    const a = lines(baseText), b = lines(text);
    let pre = 0;
    while (pre < a.length && pre < b.length && a[pre] === b[pre]) ++pre;
    let suf = 0;
    while (suf < a.length - pre && suf < b.length - pre && a[a.length - 1 - suf] === b[b.length - 1 - suf]) ++suf;
    const ma = a.slice(pre, a.length - suf), mb = b.slice(pre, b.length - suf);
    if (!ma.length && !mb.length) return [];
    const eq = matches(ma, mb) || [];
    eq.push([ma.length, mb.length]);
    const out = [];
    let i = 0, j = 0;
    for (const [ei, ej] of eq) {
      const del = ei - i, ins = ej - j;
      if (del || ins) {
        const s = pre + j + 1;
        if (!del) out.push({ type: 'add', start: s, end: s + ins - 1 });
        else if (!ins) out.push({ type: 'delete', start: Math.max(1, s - 1), end: Math.max(1, s - 1) });
        else out.push({ type: 'modify', start: s, end: s + ins - 1 });
      }
      i = ei + 1; j = ej + 1;
    }
    return out;
  }

  return { changes, lines };
});
