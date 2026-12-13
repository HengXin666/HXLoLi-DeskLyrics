// 编辑区与预览之间的分隔条: 拖动改预览宽度, 记在 localStorage
'use strict';

(() => {
  const split = document.getElementById('split');
  const root = document.documentElement.style;
  const saved = Number(localStorage.getItem('hx.previewW'));
  if (saved) root.setProperty('--preview-w', saved + 'px');
  split.addEventListener('pointerdown', (e) => {
    split.setPointerCapture(e.pointerId);
    split.classList.add('drag');
    let w = 0;
    const move = (ev) => {
      w = Math.min(Math.max(window.innerWidth - ev.clientX, 240), window.innerWidth - 360);
      root.setProperty('--preview-w', w + 'px');
    };
    split.addEventListener('pointermove', move);
    split.addEventListener('pointerup', () => {
      split.removeEventListener('pointermove', move);
      split.classList.remove('drag');
      if (w) localStorage.setItem('hx.previewW', String(w));
    }, { once: true });
  });
})();
