// 编辑区与预览之间的分隔条: 拖动改预览宽度, 松手记进 write.json 的 ui.layout.preview (经 hx.setLayout)
'use strict';

function applySplit() {
  const w = (uiPref('layout', {}) || {}).preview;
  if (w) document.documentElement.style.setProperty('--preview-w', w + 'px');
}

(() => {
  const split = document.getElementById('split');
  const root = document.documentElement.style;
  split.addEventListener('pointerdown', (e) => {
    split.setPointerCapture(e.pointerId);
    split.classList.add('drag');
    let w = 0;
    const move = (ev) => {
      w = Math.round(Math.min(Math.max(window.innerWidth - ev.clientX, 240), window.innerWidth - 360));
      root.setProperty('--preview-w', w + 'px');
    };
    split.addEventListener('pointermove', move);
    split.addEventListener('pointerup', () => {
      split.removeEventListener('pointermove', move);
      split.classList.remove('drag');
      if (w) S.hx.setLayout('preview', w);
    }, { once: true });
  });
})();
