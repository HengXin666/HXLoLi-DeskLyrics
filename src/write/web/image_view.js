// 图片标签: 文件树里点开的图片; 默认适应窗口, 单击在适应与原始大小间切换, Ctrl+滚轮缩放
'use strict';

const IMG_ZOOMS = [0.1, 0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 6, 8];

function isImageTab(t) { return !!(t && t.image); }

function imageTab(rel, r) {
  return { rel, image: true, url: r.url, mtime: r.mtime, bytes: r.bytes, dirty: false, zoom: 0 };
}

function imageSize(bytes) {
  if (bytes < 1024) return bytes + ' B';
  if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + ' KB';
  return (bytes / 1024 / 1024).toFixed(2) + ' MB';
}

// 缩放 0 表示适应窗口: 大图缩小到放得下, 小图保持原始大小
function imageFit(img) {
  const box = $('imageView');
  const w = img.naturalWidth || 1;
  const h = img.naturalHeight || 1;
  return Math.min(1, (box.clientWidth - 48) / w, (box.clientHeight - 48) / h);
}

function imageLayout(t) {
  const img = $('imageImg');
  if (!img.naturalWidth) return;
  const z = t.zoom || imageFit(img);
  img.style.width = Math.round(img.naturalWidth * z) + 'px';
  img.style.height = Math.round(img.naturalHeight * z) + 'px';
  img.style.cursor = t.zoom ? 'zoom-out' : 'zoom-in';
  const scale = Math.round(z * 100) + '%' + (t.zoom ? '' : ' (适应)');
  report({ image: img.naturalWidth + ' × ' + img.naturalHeight + ' · ' + imageSize(t.bytes) + ' · ' + scale });
}

function showImage(t) {
  const img = $('imageImg');
  const src = t.url + '?v=' + t.mtime;
  if (img.dataset.src !== src) {
    img.dataset.src = src;
    img.style.width = img.style.height = '';
    img.onload = () => S.active === t && imageLayout(t);
    img.onerror = () => S.active === t && report({ image: '图片读不出来' });
    img.src = src;
  } else imageLayout(t);
}

// 缩放后让 (x, y) (图上的相对位置 0..1) 留在视口里的 (vx, vy) 处
function setZoom(t, z, at) {
  const box = $('imageView');
  const img = $('imageImg');
  t.zoom = z;
  imageLayout(t);
  if (!at) return;
  box.scrollLeft = img.offsetLeft + at.x * img.offsetWidth - at.vx;
  box.scrollTop = img.offsetTop + at.y * img.offsetHeight - at.vy;
}

function anchorOf(e) {
  const r = $('imageImg').getBoundingClientRect();
  const b = $('imageView').getBoundingClientRect();
  return { x: (e.clientX - r.left) / r.width, y: (e.clientY - r.top) / r.height, vx: e.clientX - b.left, vy: e.clientY - b.top };
}

function wireImageView() {
  const box = $('imageView');
  const img = $('imageImg');
  img.addEventListener('click', (e) => {
    const t = S.active;
    if (isImageTab(t)) setZoom(t, t.zoom ? 0 : 1, anchorOf(e));
  });
  box.addEventListener('wheel', (e) => {
    const t = S.active;
    if (!isImageTab(t) || !e.ctrlKey) return;
    e.preventDefault();
    const cur = t.zoom || imageFit(img);
    const next = e.deltaY < 0 ? IMG_ZOOMS.find((z) => z > cur + 1e-3) : [...IMG_ZOOMS].reverse().find((z) => z < cur - 1e-3);
    if (next) setZoom(t, next, anchorOf(e));
  }, { passive: false });
  new ResizeObserver(() => isImageTab(S.active) && !S.active.zoom && imageLayout(S.active)).observe(box);
}
