// M2 对照: headless Chrome 直接加载博客的 static/music/ass-worker (定制 SubtitlesOctopus),
// 按 AssLyrics.tsx 的选项与字体写入方式建实例, 在 Worker 的 renderCanvas 消息进 canvas 之前截获原始 RGBA,
// 与 hxdl-render-frame 的 .rgba/.json 逐字节比对.
//
// 用法: node run.cjs <cases.json> <out_dir>
//   cases.json: [{name, ass, fontsDir, times:[ms], native: "<前缀>"}]  (native 前缀同 hxdl-render-frame 的 out 去掉 .png)
// 环境变量: HXDL_WORKER_DIR (默认 blog/HXLoLi/static/music/ass-worker), HXDL_PLAYWRIGHT, HXDL_CHROME
const fs = require('fs');
const path = require('path');
const http = require('http');

const PW = process.env.HXDL_PLAYWRIGHT || '/home/hx/Loli/code/HX-Home/apps/multica-ai-management/node_modules/playwright-core';
const CHROME = process.env.HXDL_CHROME || '/usr/sbin/google-chrome-stable';
const WORKER_DIR = process.env.HXDL_WORKER_DIR || '/home/hx/Loli/code/HXLoLis/blog/HXLoLi/static/music/ass-worker';
const { chromium } = require(PW);

const [casesPath, outDir] = process.argv.slice(2);
const cases = JSON.parse(fs.readFileSync(casesPath, 'utf8'));
fs.mkdirSync(outDir, { recursive: true });

const PAGE = `<!doctype html><meta charset="utf-8"><body style="margin:0;background:#000">
<canvas id="c" width="1920" height="1080"></canvas>
<script src="/w/subtitles-octopus.js"></script></body>`;

function serve() {
  const srv = http.createServer((req, res) => {
    const u = decodeURIComponent(new URL(req.url, 'http://x').pathname);
    let file = null;
    if (u === '/' || u === '/index.html') { res.writeHead(200, { 'content-type': 'text/html' }); return res.end(PAGE); }
    if (u === '/w/subtitles-octopus-worker.js' && process.env.HXDL_WORKER_LOG) {
      // 诊断用: 在 initLibrary 之后打开 libass 日志 (字体选择等), 不影响渲染
      const js = fs.readFileSync(path.join(WORKER_DIR, 'subtitles-octopus-worker.js'), 'utf8')
        .replace('self.octObj.setDropAnimations(', `self.octObj.setLogLevel(${Number(process.env.HXDL_WORKER_LOG)});self.octObj.setDropAnimations(`);
      res.writeHead(200, { 'content-type': 'text/javascript' });
      return res.end(js);
    }
    if (u.startsWith('/w/')) file = path.join(WORKER_DIR, u.slice(3));
    else if (u.startsWith('/abs/')) file = u.slice(4);
    if (!file || !fs.existsSync(file)) { res.writeHead(404); return res.end(); }
    const ext = path.extname(file);
    const type = ext === '.js' ? 'text/javascript' : ext === '.wasm' ? 'application/wasm' : 'application/octet-stream';
    res.writeHead(200, { 'content-type': type });
    fs.createReadStream(file).pipe(res);
  });
  return new Promise((ok) => srv.listen(0, '127.0.0.1', () => ok(srv)));
}

function imagesOf(assText) {
  const set = new Set();
  for (const m of assText.matchAll(/\\[1-4]img\(([^)]+)\)/g)) set.add(m[1].trim());
  return [...set];
}

function compare(a, b) {
  let bytesDiff = 0, pxDiff = 0, maxAbs = 0;
  const hist = [0, 0, 0, 0, 0]; // |d| = 1, 2, 3-8, 9-32, >32
  for (let i = 0; i < a.length; i += 4) {
    let px = false;
    for (let c = 0; c < 4; c++) {
      const d = Math.abs(a[i + c] - b[i + c]);
      if (d) {
        bytesDiff++; px = true; if (d > maxAbs) maxAbs = d;
        hist[d === 1 ? 0 : d === 2 ? 1 : d <= 8 ? 2 : d <= 32 ? 3 : 4]++;
      }
    }
    if (px) pxDiff++;
  }
  return { bytesDiff, pxDiff, pxTotal: a.length / 4, pctPx: (100 * pxDiff) / (a.length / 4), maxAbs, hist };
}

(async () => {
  const srv = await serve();
  const base = `http://127.0.0.1:${srv.address().port}`;
  const browser = await chromium.launch({ executablePath: CHROME, args: ['--no-sandbox'] });
  const summary = [];
  for (const c of cases) {
    const ctx = await browser.newContext({ viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1 });
    const page = await ctx.newPage();
    const logs = [];
    page.on('console', (m) => logs.push(m.text().slice(0, 300)));
    page.on('pageerror', (e) => logs.push('pageerror ' + e.message));
    await page.goto(base + '/index.html');
    const assText = fs.readFileSync(c.ass, 'utf8');
    const fonts = fs.readdirSync(c.fontsDir).filter((n) => !n.startsWith('.')).sort();
    const job = {
      assUrl: '/abs' + c.ass,
      fonts: fonts.map((n) => ({ name: n, url: '/abs' + fs.realpathSync(path.join(c.fontsDir, n)) })),
      images: imagesOf(assText).map((p) => ({ path: p, url: '/abs' + path.join(path.dirname(c.ass), p) })),
      times: c.times,
    };
    const t0 = Date.now();
    const res = await page.evaluate(async (job) => {
      const sub = await (await fetch(job.assUrl)).text();
      const canvas = document.getElementById('c');
      let jso;
      await new Promise((ok, bad) => {
        jso = new window.SubtitlesOctopus({
          canvas, workerUrl: '/w/subtitles-octopus-worker.js', legacyWorkerUrl: '/w/subtitles-octopus-worker-legacy.js',
          subContent: sub, fonts: [], fallbackFont: 'default.woff2', availableFonts: {}, debug: false,
          renderMode: 'wasm-blend', targetFps: 24, prescaleFactor: 0.8, prescaleHeightLimit: 1080, maxRenderHeight: 720,
          onReady: ok, onError: bad,
        });
      });
      const w = jso.worker;
      // 屏障: get-styles 在 Worker 里同步处理, 它的回复到达时之前的消息 (含同步渲染) 都已处理完
      const step = (fn) => new Promise((ok) => {
        const frames = [];
        const h = (e) => {
          const d = e.data;
          if (d.target === 'canvas' && d.op === 'renderCanvas') frames.push(d);
          else if (d.target === 'get-styles') { w.removeEventListener('message', h); ok(frames); }
        };
        w.addEventListener('message', h);
        fn();
        w.postMessage({ target: 'get-styles' });
      });
      // 与 AssLyrics.tsx 同序: resize(1920,1080) -> 写贴图 -> 写字体 -> setTrack
      await step(() => jso.resize(1920, 1080));
      for (const im of job.images) {
        const r = await fetch(im.url);
        if (r.ok) jso.writeFile(im.path, new Uint8Array(await r.arrayBuffer()));
      }
      for (const f of job.fonts) {
        const buf = await (await fetch(f.url)).arrayBuffer();
        jso.writeFile('/fonts/' + f.name, new Uint8Array(buf));
      }
      const tTrack = performance.now();
      await step(() => jso.setTrack(sub));
      const trackMs = performance.now() - tTrack;
      const out = [];
      for (const t of job.times) {
        await step(() => jso.setCurrentTime(99999));
        const t1 = performance.now();
        const frames = await step(() => jso.setCurrentTime(t / 1000));
        const wall = performance.now() - t1;
        const d = frames[frames.length - 1];
        if (!d || !d.canvases.length) { out.push({ t, empty: true, nframes: frames.length }); continue; }
        const cv = d.canvases[0];
        const u8 = new Uint8Array(cv.buffer);
        let s = '';
        for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000));
        out.push({ t, x: cv.x, y: cv.y, w: cv.w, h: cv.h, b64: btoa(s), spentTime: d.spentTime, blendTime: d.blendTime, wall });
      }
      return { trackMs, out };
    }, job);
    const rows = [];
    for (const r of res.out) {
      const row = { case: c.name, t: r.t };
      const metaPath = `${c.native}-${r.t}.json`;
      const nat = JSON.parse(fs.readFileSync(metaPath, 'utf8'));
      if (r.empty) { Object.assign(row, { browser: 'empty', native: nat }); rows.push(row); continue; }
      const buf = Buffer.from(r.b64, 'base64');
      fs.writeFileSync(path.join(outDir, `${c.name}-${r.t}.browser.rgba`), buf);
      const nbuf = fs.readFileSync(`${c.native}-${r.t}.rgba`);
      const sameBox = nat.x === r.x && nat.y === r.y && nat.w === r.w && nat.h === r.h;
      Object.assign(row, {
        bboxBrowser: [r.x, r.y, r.w, r.h], bboxNative: [nat.x, nat.y, nat.w, nat.h], sameBox,
        identical: sameBox && Buffer.compare(buf, nbuf) === 0,
        diff: sameBox ? compare(buf, nbuf) : null,
        wasmSpentMs: r.spentTime, wasmBlendMs: r.blendTime, nativeMs: nat.render_blend_ms, nativeBlendMs: nat.blend_ms,
      });
      rows.push(row);
    }
    console.log(JSON.stringify({ case: c.name, wasmTrackMs: res.trackMs, loadMs: Date.now() - t0 }));
    for (const r of rows) console.log(JSON.stringify(r));
    if (process.env.HXDL_WORKER_LOG) {
      const sel = logs.filter((l) => /fontselect|fallback/i.test(l));
      console.log('  libass:', [...new Set(sel)].slice(0, 20).join('\n    '));
    }
    const errs = logs.filter((l) => /error|fail|warn/i.test(l));
    if (errs.length) console.log('  console:', errs.slice(0, 5).join(' | '));
    summary.push({ case: c.name, wasmTrackMs: res.trackMs, rows });
    await ctx.close();
  }
  fs.writeFileSync(path.join(outDir, 'summary.json'), JSON.stringify(summary, null, 1));
  await browser.close();
  srv.close();
})().catch((e) => { console.error(e); process.exit(1); });
