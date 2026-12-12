// M3 实机验证: headless Chrome 打开博客开发服务器, 打开「桌面歌词」, 播放并拖动, 同时截桌面浮层与博客歌词画布
// 用法: node tools/m3-live.cjs [输出目录=/tmp/hxdl-m3-live]; 需要浮层已在运行, 会话环境在 /tmp/hxdl-session.env
const fs = require('fs');
const { execFileSync } = require('child_process');
const PW = process.env.HXDL_PLAYWRIGHT || '/home/hx/Loli/code/HX-Home/apps/multica-ai-management/node_modules/playwright-core';
const { chromium } = require(PW);

const URL = process.env.HXDL_BLOG_URL || 'http://localhost:3400/HXLoLi/';
const OUT = process.argv[2] || '/tmp/hxdl-m3-live';
const LOG = process.env.HXDL_OVERLAY_LOG || '/tmp/hxdl-m3.log';
fs.mkdirSync(OUT, { recursive: true });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const sh = (cmd) => execFileSync('bash', ['-c', `set -a; . /tmp/hxdl-session.env; set +a; ${cmd}`], { encoding: 'utf8' });
const overlayPid = () => sh('pgrep -x hx-desk-lyrics').trim().split('\n')[0];

async function main() {
  const browser = await chromium.launch({
    executablePath: '/usr/sbin/google-chrome-stable',
    headless: true,
    args: ['--autoplay-policy=no-user-gesture-required', '--mute-audio'],
  });
  const page = await browser.newPage({ viewport: { width: 1400, height: 900 } });
  // 音乐 CDN 对 Range 回 200 整文件, Chrome 因此不能拖进度; 测试里用本机音乐库的同名文件按 Range 回 206
  const MUSIC = process.env.HXDL_MUSIC || `${process.env.HOME}/Loli/code/HXLoLis/blog/HXLoLi-Music`;
  await page.route(/\.(mp3|m4a|flac|ogg|opus)(\?|$)/, async (route) => {
    const file = MUSIC + decodeURIComponent(new globalThis.URL(route.request().url()).pathname);
    if (!fs.existsSync(file)) return route.continue();
    const size = fs.statSync(file).size;
    const m = /bytes=(\d*)-(\d*)/.exec(route.request().headers().range || '');
    const start = m && m[1] ? Number(m[1]) : 0;
    const end = m && m[2] ? Math.min(Number(m[2]), size - 1) : size - 1;
    const fd = fs.openSync(file, 'r');
    const body = Buffer.alloc(end - start + 1);
    fs.readSync(fd, body, 0, body.length, start);
    fs.closeSync(fd);
    await route.fulfill({
      status: m ? 206 : 200,
      body,
      headers: {
        'Content-Type': file.endsWith('.mp3') ? 'audio/mpeg' : 'audio/mp4',
        'Accept-Ranges': 'bytes',
        'Content-Length': String(body.length),
        ...(m ? { 'Content-Range': `bytes ${start}-${end}/${size}` } : {}),
        'Access-Control-Allow-Origin': '*',
      },
    });
  });
  const consoleLines = [];
  page.on('console', (m) => consoleLines.push(`[${m.type()}] ${m.text()}`));
  // 播放器的 <audio> 不在 DOM 里: 在 play() 时记下它, 拖动进度直接改它的 currentTime (与拖进度条相同)
  await page.addInitScript(() => {
    const play = HTMLMediaElement.prototype.play;
    HTMLMediaElement.prototype.play = function (...args) {
      window.__hxAudio = this;
      return play.apply(this, args);
    };
  });
  await page.goto(URL, { waitUntil: 'domcontentloaded' });
  await page.waitForSelector('button[title="展开播放器"]', { timeout: 120000 });
  await page.click('button[title="展开播放器"]');
  const panel = page.locator('[role="dialog"][aria-label="音乐播放器"]');
  await panel.waitFor();
  const toggle = panel.getByRole('button', { name: /桌面歌词/ });
  await toggle.click();
  const status = () => toggle.getAttribute('title');

  const audio = (expr) => page.evaluate(`(() => { const a = window.__hxAudio; return ${expr}; })()`);
  const pick = async (query, title) => {
    await panel.locator('input[placeholder="搜索歌名 / 歌手 / 目录"]').fill(query);
    // 列表行的标题 (面板顶部当前曲目也有同名文字, 不能点那个)
    // 博客的歌词悬浮窗可能盖住列表, 直接派发点击
    await panel.locator('[class*="rowTitle"]', { hasText: title }).first().dispatchEvent('click');
    for (let i = 0; i < 120 && !(await audio('a && !a.paused && a.currentTime > 0.5')); i++) await sleep(500);
  };
  const waitOverlay = async (word, ms) => {
    for (let t = 0; t < ms; t += 500) {
      if ((await status())?.includes(word)) return true;
      await sleep(500);
    }
    return false;
  };
  // 刚换曲时播放器会在元数据到达后把进度设回起点, 所以拖动后确认, 没生效就再拖
  const seekTo = async (sec) => {
    // CF 首次回源不带 Range 时只能在下完后拖动: 等 seekable 覆盖目标
    for (let i = 0; i < 120; i++) {
      if (await audio(`a.seekable.length > 0 && a.seekable.end(a.seekable.length - 1) >= ${sec}`)) break;
      await sleep(500);
    }
    for (let i = 0; i < 10; i++) {
      await audio(`(a.currentTime = ${sec}, 0)`);
      await sleep(700);
      if (Math.abs((await audio('a.currentTime')) - sec) < 3) return;
    }
    const info = await audio('JSON.stringify({src: a.src.slice(0, 120), t: a.currentTime, rs: a.readyState, seekable: Array.from({length: a.seekable.length}, (_, i) => [a.seekable.start(i), a.seekable.end(i)]), dur: a.duration, paused: a.paused})');
    throw new Error(`seek to ${sec} did not stick: ${info}`);
  };
  const lyricsOn = panel.getByRole('button', { name: '歌词', exact: true });
  // 用面板的播放/暂停按钮 (走 store, 与用户点击相同), 直接 audio.pause() 不会更新播放器状态
  const pause = () => panel.locator('button[title="暂停"]').first().click();
  const resume = () => panel.locator('button[title="播放"]').first().click();
  const shoot = async (name) => {
    // 暂停后两边停在同一时刻, 再分别截图
    await pause();
    await sleep(1200);
    const t = await audio('a.currentTime');
    sh(`spectacle -b -n -f -o ${OUT}/${name}-desk.png >/dev/null 2>&1`);
    const canvas = page.locator('canvas:visible').first();
    await canvas.screenshot({ path: `${OUT}/${name}-blog.png` });
    console.log(`shot ${name} at audio ${t.toFixed(3)} s`);
    await resume();
    return t;
  };
  // 没装 pidstat: 用 /proc/<pid>/stat 的 utime+stime 差 (时钟滴答) 算单核占用
  const ticks = (pid) => {
    const f = fs.readFileSync(`/proc/${pid}/stat`, 'utf8').split(') ')[1].split(' ');
    return Number(f[11]) + Number(f[12]);
  };
  const cpu = async (label, secs) => {
    const pid = overlayPid();
    const hz = Number(sh('getconf CLK_TCK'));
    const a = ticks(pid);
    const t0 = Date.now();
    await sleep(secs * 1000);
    const pct = ((ticks(pid) - a) / hz) / ((Date.now() - t0) / 1000) * 100;
    const line = `cpu ${label}: ${pct.toFixed(2)}% of one core over ${secs} s (pid ${pid})`;
    console.log(line);
    fs.appendFileSync(`${OUT}/cpu.txt`, line + '\n');
  };

  // 1. Bravely You: 播放, 拖到 160 s, 截两张, 量 CPU
  await pick('Bravely', 'Bravely You');
  if ((await lyricsOn.getAttribute('data-on')) === null) await lyricsOn.click();
  console.log('overlay ready:', await waitOverlay('播放中', 60000), await status());
  await seekTo(160);
  await sleep(3000);
  await shoot('bravely-1');
  await sleep(2500);
  await shoot('bravely-2');
  await seekTo(60); // 往回拖
  await sleep(2000);
  await shoot('bravely-seekback');
  await cpu('bravely-playing', 20);
  await pause();
  await sleep(1500);
  await cpu('paused', 20);
  await resume();

  // 2. 華鳥風月: 81 MB ASS + 贴图
  await pick('華鳥', '華鳥風月 (花鸟风月)');
  console.log('overlay ready:', await waitOverlay('播放中', 180000), await status());
  await seekTo(170);
  await sleep(4000);
  await shoot('kachou-1');
  await cpu('kachou-playing', 20);
  await pause();
  fs.writeFileSync(`${OUT}/console.txt`, consoleLines.join('\n'));
  const drift = fs.readFileSync(LOG, 'utf8').split('\n').filter((l) => l.includes('[sync]'));
  fs.writeFileSync(`${OUT}/sync.txt`, drift.join('\n'));
  console.log(drift.slice(-6).join('\n'));
  await browser.close();
}

main().catch((e) => { console.error(e); process.exit(1); });
