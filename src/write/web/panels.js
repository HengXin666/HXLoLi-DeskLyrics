// 写作窗口的按钮与对话框: 新建, 精确预览, VSCode, 专注, 发布, 设置, 快捷键
'use strict';

// ---------- 新建 ----------
async function newPost(kind, title) {
  const r = await call('newPost', kind, title || '');
  if (r.error) { toast(r.error, true); return; }
  await openDoc(r.rel, r.line, r.column);
  await revealInTree(r.rel);
  toast(r.created ? '已新建 ' + r.rel : '已打开 ' + r.rel);
}

function newDaily() {
  const k = (S.info.kinds || []).find((x) => !x.askTitle) || (S.info.kinds || [])[0];
  if (!k) { toast('配置里没有内容类型', true); return; }
  if (k.askTitle) askNew(k.id); else newPost(k.id, '');
}

function askNew(kindId) {
  const sel = $('newKind');
  sel.textContent = '';
  for (const k of S.info.kinds || []) {
    const o = document.createElement('option');
    o.value = k.id;
    o.textContent = k.label + (k.askTitle ? '' : ' (标题自动)');
    sel.append(o);
  }
  const def = (S.info.kinds || []).find((k) => k.askTitle);
  sel.value = kindId || (def ? def.id : sel.value);
  $('newTitle').value = '';
  $('dlgNew').showModal();
  $('newTitle').focus();
}

$('dlgNew').addEventListener('close', () => {
  if ($('dlgNew').returnValue === 'ok') newPost($('newKind').value, $('newTitle').value);
});

// ---------- 精确预览 ----------
function exactOpen() {
  if (!S.active) { toast('先打开一篇文档', true); return; }
  document.body.classList.remove('no-preview');
  $('btnPreview').classList.add('on');
  $('exactBar').hidden = false;
  $('previewFrame').hidden = true;
  $('exactFrame').hidden = false;
  call('exactStart', S.active.rel, S.active.model.getValue());
}

function exactClose() {
  call('exactStop');
  $('exactBar').hidden = true;
  $('exactFrame').hidden = true;
  $('exactFrame').src = 'about:blank';
  $('previewFrame').hidden = false;
  renderPreview(true);
}

function onExact(st) {
  if ($('exactBar').hidden) return;
  const label = { starting: '正在启动 ', ready: '', failed: '失败: ', stopped: '已停止' }[st.phase] || '';
  $('exactState').textContent = label + (st.phase === 'failed' ? (st.log || '').split('\n').filter(Boolean).slice(-2).join(' ') : st.url);
  if (st.phase === 'ready' && $('exactFrame').src !== st.url) $('exactFrame').src = st.url;
}

// 切换文档时精确预览跟着走
window.addEventListener('hx-active', async () => {
  if ($('exactBar').hidden || !S.active) return;
  const url = await call('exactUrl', S.active.rel, S.active.model.getValue());
  call('exactStart', S.active.rel, S.active.model.getValue());
  if ($('exactFrame').src !== url && !$('exactState').textContent.startsWith('正在')) $('exactFrame').src = url;
});

// ---------- VSCode ----------
async function openVscode() {
  if (!S.active) { toast('先打开一篇文档', true); return; }
  await save(S.active);
  const p = S.editor.getPosition() || { lineNumber: 1, column: 1 };
  const err = await call('openInEditor', S.active.rel, p.lineNumber, p.column);
  if (err) toast(err, true, 6000); else toast('已在 ' + (S.info.editor || '编辑器') + ' 中打开');
}

// ---------- 专注 ----------
const focusTimer = { start: 0, tick: 0 };

function setFocus(on) {
  document.body.classList.toggle('focus', on);
  call('setFullScreen', on);
  clearInterval(focusTimer.tick);
  $('stTimer').hidden = true;
  if (on && uiPref('timer', false)) {
    focusTimer.start = Date.now();
    $('stTimer').hidden = false;
    const draw = () => {
      const s = Math.floor((Date.now() - focusTimer.start) / 1000);
      $('stTimer').textContent = '⏱ ' + String(Math.floor(s / 60)).padStart(2, '0') + ':' + String(s % 60).padStart(2, '0');
    };
    draw();
    focusTimer.tick = setInterval(draw, 1000);
  }
  S.editor && S.editor.focus();
}

function togglePreview() {
  const off = document.body.classList.toggle('no-preview');
  $('btnPreview').classList.toggle('on', !off);
  if (!off) renderPreview(true);
}

function toggleTree() { document.body.classList.toggle('no-tree'); }

// ---------- 发布 ----------
function drawPublish(st) {
  const ol = $('pubStages');
  ol.textContent = '';
  for (const s of st.stages || []) {
    const li = document.createElement('li');
    li.className = s.status;
    li.textContent = s.label;
    ol.append(li);
  }
  const links = $('pubLinks');
  links.textContent = '';
  const add = (href, text) => {
    const a = document.createElement('a');
    a.href = '#';
    a.textContent = text;
    a.onclick = (e) => { e.preventDefault(); S.hx.openUrl(href); };
    links.append(a);
  };
  if (st.prUrl) add(st.prUrl, 'PR');
  if (st.liveUrl) add(st.liveUrl, st.phase === 'done' && !st.dryRun ? '线上页面' : '上线后的地址 ' + st.liveUrl);
  const log = $('pubLog');
  log.textContent = st.log || '';
  log.scrollTop = log.scrollHeight;
  const running = st.phase === 'running';
  $('pubGo').disabled = running;
  $('pubCancel').hidden = !running;
  $('pubDry').disabled = running;
  if (st.phase === 'done') $('pubHint').textContent = st.dryRun ? '试运行完成, 没有推送也没有开 PR' : '完成';
  else if (st.phase === 'failed') $('pubHint').textContent = st.error;
}

async function openPublish() {
  if (!S.active) { toast('先打开一篇文档', true); return; }
  await save(S.active);
  $('pubDoc').textContent = S.active.rel;
  const mode = { auto: '推送后开 PR, 检查通过后自动合并', now: '推送后开 PR 并立即合并', manual: '推送后只开 PR, 由你合并' };
  $('pubHint').textContent = (mode[S.info.merge] || '') + '; 在独立 worktree 里提交, 不动你的主检出';
  const st = await call('publishState');
  if (st.phase === 'running') drawPublish(st);
  else { $('pubStages').textContent = ''; $('pubLinks').textContent = ''; $('pubLog').textContent = ''; $('pubGo').disabled = false; $('pubCancel').hidden = true; $('pubDry').disabled = false; }
  $('dlgPublish').showModal();
}

$('pubGo').onclick = async () => {
  if (!S.active) return;
  await save(S.active);
  call('publish', S.active.rel, $('pubDry').checked);
};
$('pubCancel').onclick = () => call('cancelPublish');
$('pubClose').onclick = () => $('dlgPublish').close();

// ---------- 设置 ----------
let jsonEditor = null;

// 设置框里的 snippets 开关改的是当前 profile
function activeProfileOf(cfg) {
  const ps = cfg.profiles || [];
  return ps.find((p) => p.id === cfg.active) || ps[0] || {};
}

async function openSettings() {
  const cfg = await call('config');
  const sn = activeProfileOf(cfg).snippets || {};
  $('setSnipVscode').checked = !!sn.vscode;
  $('setSnipSuggest').checked = uiPref('snippetSuggest', true);
  $('setSnipFile').textContent = (await call('snippets')).profileFile || '';
  $('setRepo').textContent = S.info.repo || '(未选择)';
  $('setPath').textContent = '~/.config/hxloli-studio/write.json';
  $('setFont').value = uiPref('fontSize', 15);
  $('setWrap').checked = uiPref('wordWrap', true);
  $('setTimer').checked = uiPref('timer', false);
  $('setErr').textContent = '';
  $('dlgSettings').showModal();
  if (!jsonEditor) {
    jsonEditor = S.monaco.editor.create($('setJson'), {
      language: 'json', theme: 'hx-dark', automaticLayout: true, minimap: { enabled: false }, fontSize: 13, tabSize: 2,
    });
  }
  jsonEditor.setValue(JSON.stringify(cfg, null, 2));
}

async function saveSettings() {
  let cfg;
  try { cfg = JSON.parse(jsonEditor.getValue()); } catch (e) { $('setErr').textContent = 'JSON 有误: ' + e.message; return; }
  cfg.ui = Object.assign({}, cfg.ui, {
    fontSize: Number($('setFont').value) || 15,
    wordWrap: $('setWrap').checked,
    timer: $('setTimer').checked,
    snippetSuggest: $('setSnipSuggest').checked,
  });
  const prof = activeProfileOf(cfg);
  prof.snippets = Object.assign({}, prof.snippets, { vscode: $('setSnipVscode').checked });
  const err = await call('saveConfig', cfg);
  if (err) { $('setErr').textContent = err; return; }
  $('dlgSettings').close();
  toast('设置已保存');
}

$('setSave').onclick = saveSettings;
$('setCancel').onclick = () => $('dlgSettings').close();
$('setPick').onclick = async () => {
  const dir = await call('pickRepo');
  if (!dir) return;
  $('setRepo').textContent = dir;
  jsonEditor.setValue(JSON.stringify(await call('config'), null, 2));
};
$('setReset').onclick = async () => {
  const d = await call('defaults');
  const repo = S.info.repo;
  for (const p of d.profiles) if (p.id === d.active) p.repo = repo;
  jsonEditor.setValue(JSON.stringify(d, null, 2));
};

// ---------- 分栏 ----------
(() => {
  const split = $('split');
  split.addEventListener('pointerdown', (e) => {
    split.setPointerCapture(e.pointerId);
    const move = (ev) => {
      const w = Math.min(Math.max(window.innerWidth - ev.clientX, 240), window.innerWidth - 360);
      document.documentElement.style.setProperty('--preview-w', w + 'px');
    };
    split.addEventListener('pointermove', move);
    split.addEventListener('pointerup', () => split.removeEventListener('pointermove', move), { once: true });
  });
})();

// ---------- 按钮, 快捷键, 来自命令行的请求 ----------
$('btnDaily').onclick = newDaily;
$('btnNew').onclick = () => askNew();
$('btnPreview').onclick = togglePreview;
$('btnTree').onclick = toggleTree;
$('btnExact').onclick = exactOpen;
$('btnExactClose').onclick = exactClose;
$('btnVscode').onclick = openVscode;
$('btnFocus').onclick = () => setFocus(!document.body.classList.contains('focus'));
$('btnPublish').onclick = openPublish;
$('btnSettings').onclick = openSettings;
$('btnPickRepo').onclick = () => call('pickRepo');

const keys = {
  'ctrl+alt+d': newDaily,
  'ctrl+alt+n': () => askNew(),
  'ctrl+alt+o': openVscode,
  'ctrl+alt+p': openPublish,
  'ctrl+b': toggleTree,
  'ctrl+shift+v': togglePreview,
  'f11': () => setFocus(!document.body.classList.contains('focus')),
};
window.addEventListener('keydown', (e) => {
  const k = (e.ctrlKey ? 'ctrl+' : '') + (e.altKey ? 'alt+' : '') + (e.shiftKey ? 'shift+' : '') + e.key.toLowerCase();
  let fn = keys[k];
  if (k === 'escape' && document.body.classList.contains('focus') && !document.querySelector('dialog[open]')) fn = () => setFocus(false);
  if (!fn) return;
  e.preventDefault();
  e.stopPropagation();
  fn();
}, true);

window.addEventListener('hx-info', () => {
  if (S.hx.__wired) return;
  S.hx.__wired = true;
  S.hx.exactChanged.connect(onExact);
  S.hx.publishChanged.connect(drawPublish);
});

window.addEventListener('hx-request', (e) => {
  const r = e.detail;
  if (r.type === 'open') openDoc(r.rel, r.line, r.column).then(() => revealInTree(r.rel));
  else if (r.type === 'ask') askNew(r.kind);
  else if (r.type === 'error') toast(r.text, true, 6000);
});
