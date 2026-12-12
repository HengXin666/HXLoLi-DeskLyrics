# M2 结果: 原生渲染与博客 wasm 逐字节一致 + CPU

> 2026-12-12, overlay-m2. 机器: i9-13980HX, Arch, gcc 16.2.1, cmake 4.5.1.
> 结论: **用 fork 同版本依赖 + musl qsort 原生编译后, 13 帧 (3 首歌 x 3 时刻 + 4 帧溯源用合成 ASS) 与博客 Worker 的 renderBlend 输出逐字节相同.**
> 卡拉 OK 重曲目 1920x1080 @30 fps 单核 10-16%, 整机 (32 线程) 约 0.5%.

## 1. 溯源: 博客部署的 wasm 是不是 fork master

| 证据 | 结果 |
| --- | --- |
| fork CI 产物 (Emscripten workflow 的 `js` artifact) | 已过期, `gh api .../actions/runs/<id>/artifacts` 为空; 本机无 emcc, 没有重编 wasm 比 sha256 |
| 博客 `static/music/ass-worker/subtitles-octopus.js` 与 fork `src/subtitles-octopus.js` | **逐字节相同** (`diff` 为空) |
| 博客 worker.js 与 fork `src/pre-worker.js`/`post-worker.js` | 源码里 ≥4 字符的字符串常量全部出现在压缩后的 worker.js 中 (缺的 5 个是被压缩器拆开的拼接串); IDL 里每个方法名都在 |
| wasm 内嵌字符串 | `tarball: 0.17.0` (fork libass 的 `CONFIG_SOURCEVERSION`), `FriBidi 1.0.12`, fontconfig 回落配置 `/code/dist/libraries/...` (fork Docker 构建路径) |
| 时间线 | fork 最后一个改 libass 的提交 21839a5 (2026-03-14 16:49, `\fsvp`/`\moves3`/`\moves4`), CI 17:07 成功; 博客引入新引擎的提交 c224cee80e 在 17:40 |
| 行为 | `harness/provenance.ass` 用 `\moves3` + `\fsvp` (21839a5 才有) + `\1img`+`\frz` (960e283 的逆变换修正): 4 个时刻与 fork master (91ba0f7) 原生构建**逐字节相同**; 旧版会把 `\moves3` 行画在屏幕中央 |

判断: **高可信** — 部署的 wasm 的 libass/renderBlend 就是 fork master (91ba0f7, 其后 2 个提交只改文档). 唯一没排除的是 "用 master 源码 + 未提交的本地改动" 编出, 但 13 帧逐字节一致使这种改动即使存在也不影响这些路径.
附带: `\moves3` 那行在 t>0 时 wasm 与原生**都**不显示 (疑似 fork 的 `\moves3` 实现问题, 与本项目无关, 未深究).

## 2. 构建

```
render/
  CMakeLists.txt            独立子项目; 顶层可 add_subdirectory(render), 目标 hxdl_render (静态库)
  blend.h / blend.cpp       hxdl::OctopusRenderer; blend.cpp 由 tools/gen_blend.py 从 fork SubtitleOctopus.cpp 生成,
                            renderBlend / ReusableBuffer2D / VSFilterMod 贴图逻辑逐字保留, 只替换 4 处 (见脚本头)
  fontset.{h,cpp}           每首歌的字体目录 + 同 fork assets/fonts.conf 形状的 fonts.conf, FcConfigParseAndLoad 自检
  libass_config.h           手写 config.h: freetype/fribidi/harfbuzz/fontconfig/iconv 开, ASM=0, 无 libunibreak, 版本串 "tarball: 0.17.0"
  third_party/libass        fork lib/libass/libass @ 91ba0f7 (C 源码 + COPYING)
  third_party/octopus       fork src/SubtitleOctopus.cpp, stb_image.h, assets/fonts.conf, LICENSE
  third_party/musl_qsort    emscripten 3.1.73 的 musl qsort (smoothsort), 改名 hxdl_musl_qsort
  third_party/stb           stb_image_write.h (只给工具写 PNG)
  deps/build-fork-deps.sh   用 fork lib/ 源码按其 Makefile 开关静态编译 fribidi/expat/brotli/freetype/harfbuzz/fontconfig
  tools/                    hxdl-render-frame, hxdl-render-bench, prepare_fonts.py, diff_rgba.py, gen_blend.py
  harness/                  run.cjs (headless Chrome 截获 Worker 原始 RGBA), m2-verify.sh, provenance.ass
```

复现:

```
render/deps/build-fork-deps.sh ~/hark-proto/octopus-fork ~/hark-proto/hxdl-deps     # ~2 分钟
cmake -S render -B /tmp/hxdl-render -G Ninja -DCMAKE_BUILD_TYPE=Release -DHXDL_DEPS_PREFIX=~/hark-proto/hxdl-deps
ninja -C /tmp/hxdl-render
render/harness/m2-verify.sh /tmp/hxdl-render            # 13/13 identical
```

`HXDL_DEPS_PREFIX` 留空则用系统库 (会给 CMake 警告). 从空前缀全新跑一遍脚本已验证 (13/13).

### 为什么必须用 fork 的依赖, 还要换 qsort

| 构建 | prov (4) | Bravely You (3) | ろりこん assfx (3) | 華鳥風月 (3) |
| --- | --- | --- | --- | --- |
| 系统依赖 (FT 2.15 / HB 15.1 / FC 2.18.4), glibc qsort | 4 不同 (包围盒宽 1-2 px) | 3 不同 | 3 相同 | 3 相同 |
| fork 依赖 (FT 2.12.1 / HB 5.3.1 / FriBidi 1.0.12 / FC 2.14.1), glibc qsort | 4 相同 | 3 不同 (5.2% 像素, 最大差 192) | 3 相同 | 3 相同 |
| **fork 依赖 + musl qsort (当前)** | **4 相同** | **3 相同** | **3 相同** | **3 相同** |

Bravely You 的根因 (用 `HXDL_ASS_LOG=6` 与对照页的 `HXDL_WORKER_LOG=6` 对比 libass 日志得出): 样式字体 (華康宗楷體W7 等) 都不在, libass 走 fontconfig 兜底; `cache_fallbacks()` 的 `FcFontSort` 里 `kfx-subset.ttf` (Noto Sans CJK JP, CFF) 与 `NotoSansSC-Regular.ttf` 的 400 字重实例同分, 同分时的先后由 `qsort` 决定. glibc 的 qsort 是稳定的, 排出 NotoSansSC 在前; musl (emscripten) 的 smoothsort 不稳定, 排出 kfx-subset 在前. 于是 kfx-subset 收录的那 129 个字形用了不同字体. 把 fontconfig、freetype、libass 的 `qsort` 都换成同一份 musl smoothsort (`-Dqsort=hxdl_musl_qsort`) 后一致. 与 LANG 无关 (libass 在排序前删掉了 FC_LANG; 实测 zh_CN / en_US / C 结果相同).
另做过 `-m32` 构建对照 (排除 ILP32/long 宽度), 不是原因.

编译开关: `-O3 -fno-fast-math -ffp-contract=off`, libass `--disable-asm` 等价 (只编 `ass_rasterizer_c.c`).

## 3. 字体与设置 (与 Worker 一致的点)

- 帧尺寸 1920x1080 (预处理模式), 不设 storage size / margins / hinting / shaper (都是 libass 默认), `ass_set_extract_fonts(1)`, 缓存上限默认 (博客没传 libassMemoryLimit).
- `ass_set_fonts(r, "<dir>/.fallback-default.woff2", NULL, FONTCONFIG, <fonts.conf>, 1)`; fonts.conf 只含该目录与 fork 的三条别名.
- 每首歌的字体: `tools/prepare_fonts.py` 复刻 `AssLyrics.tsx`: `detail.assFontMap` 值 + `detail.fonts` 按 `/static/...` 去重, 无同名 NotoSansSC 时补 `NotoSansSC-Regular.ttf`, 按文件名放进目录 (符号链接), 再加博客的 `default.woff2` 作 `.fallback-default.woff2`.
- `\1img` 路径相对 ASS 所在目录 (工具 chdir 到 ASS 目录, 对应博客把相对路径写进 Worker FS 的 `/`).
- 时间: 与浏览器一样传秒 `ms/1000.0`, 由 fork 代码 `(int)(tm*1000)` 截断.

## 4. 逐字节比对 (fork 依赖 + musl qsort)

对照方法: `harness/run.cjs` 起本地静态服务, headless Chrome 只加载博客 `static/music/ass-worker/*` (不是博客程序), 选项与 `AssLyrics.tsx` 相同 (`renderMode:'wasm-blend'`, `targetFps:24`, `fallbackFont:'default.woff2'`, `fonts:[]`), 顺序 `resize(1920,1080)` → 写贴图 → 写 `/fonts/<名>` → `setTrack`; 每个时刻先 `setCurrentTime(99999)` 再 `setCurrentTime(T)`, 用 `get-styles` 作屏障, 在主线程 `worker.addEventListener('message')` 里取 `renderCanvas` 的 `canvases[0].buffer` (进 canvas 之前的非预乘 RGBA).

| 曲目 | 时刻 ms | 包围盒 x,y,w,h | 结果 | wasm 单帧 ms (冷) | 原生单帧 ms (冷) |
| --- | --- | --- | --- | --- | --- |
| 溯源 provenance.ass | 0 | 10,173,1282,820 | 相同 | 13.5 | 7.1 |
| | 2500 | 639,522,653,524 | 相同 | 7.7 | 4.6 |
| | 5000 | 同上 | 相同 | 7.6 | 2.5 |
| | 7500 | 同上 | 相同 | 6.8 | 3.2 |
| Lia - Bravely You (1280x720 缩放, 发光模糊) | 30500 | 561,9,795,1071 | 相同 | 43.7 | 6.5 |
| | 166400 | 295,9,1349,1071 | 相同 | 26.3 | 7.9 |
| | 294250 | 442,8,1091,1072 | 相同 | 16.4 | 10.5 |
| ろりこんでよかった~ (assfx, 18475 行) | 59300 | 508,780,877,267 | 相同 | 45.8 | 11.3 |
| | 156700 | 453,814,975,231 | 相同 | 17.9 | 6.1 |
| | 183150 | 499,732,910,348 | 相同 | 17.1 | 12.3 |
| 華鳥風月 (81 MB, 7086 处 `\1img`) | 34200 | 365,783,1196,272 | 相同 | 100.0 | 40.5 |
| | 161500 | 361,806,931,249 | 相同 | 46.6 | 36.6 |
| | 175600 | 370,805,1044,227 | 相同 | 44.0 | 30.5 |

"相同" = 包围盒相同且 RGBA 字节全等 (最大差 0, 差异像素 0%). 冷 = 新建 renderer 后的单帧, 含字形缓存填充. ASS 解析: 華鳥風月原生 167 ms, wasm 1056 ms.

## 5. CPU (hxdl-render-bench, 与 Worker blendRender 同调用方式 force=0, 10 s @ 30 fps = 300 帧, 热缓存第 2-3 轮)

| 曲目 / 区间 | changed=0 | 每帧均值 | p95 | 其中 blend | 包围盒均值 | 单核 | 32 线程整机 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Bravely You 160-170 s (上下两行 + 发光) | 0/300 | 5.0-5.2 ms | 6.2-7.0 ms | 4.2-4.4 ms | 1.24 MP | 15.0-15.6% | ~0.48% |
| ろりこん assfx 150-160 s | 0/300 | 3.6-3.9 ms | 6.1-6.8 ms | 2.5-2.6 ms | 0.20 MP | 10.7-11.4% | ~0.35% |
| 華鳥風月 170-180 s (贴图最密) | 9/300 | 2.2-2.3 ms | 3.6-3.8 ms | 1.8-2.0 ms | 0.18 MP | 6.5-6.9% | ~0.21% |

- `detect_change=0` 很少: 这些曲目每帧都有 `\kf`/`\t`/`\move` 动画, libass 每帧都报 2. 只在两行之间无动画的空档才出现 0. 所以 "changed==0 就不合成" 省不了多少, 省 CPU 要靠第 10 节的帧率与包围盒手段.
- 不含后续的裁剪缩放与 Wayland 提交 (M3 再测).
- 瓶颈是 renderBlend: Bravely You 上下两行时包围盒把中间 ~900 px 空白也算进去 (1349x920 float 缓冲), blend 占 85%. 优化方向 (会改动与 fork 逐字同源的代码, 需另行比对): 按两块分别合成, 或跳过全透明行; 不影响 libass 部分.
- 设计文档第 10 节 "普通卡拉 OK 6-15%" 的估计与实测相符; "重特效 15-60%" 偏高, 華鳥風月实测 7%.

## 6. 已知问题与限制

- 只能保证 "同样的字体文件" 时一致: 线上博客从 CDN 取字体, 若某曲 detail 指向 `static/cdn/subset/` 的子集字体, 守护进程必须用同一份子集 (按 detail 取, 不要换成完整字体).
- 未比对 `\moves4`, `\2img..\4img`, `\fsc`; 未覆盖博客 "兜底字体到齐前" 的中间态 (只比稳态).
- 生成的 `blend.cpp` 约 850 行, 超过仓库 500 行约定; 它是 fork 源码的机械复制, 拆分会破坏 "逐字同源", 故保留.
- `deps/build-fork-deps.sh` 首次会从 ftp.gnu.org 下 gperf 3.1 源码编一个 (系统没装 gperf).

## 7. 按簇合成 (M3)

`OctopusRenderer::renderClusters`: 图层按矩形相交 (含 4 px 间隙) 反复合并成包围盒互不相交的簇, 每簇交给 fork 的 `blendList` (由 `gen_blend.py` 把 `renderBlend` 在 `ass_render_frame` 之后拆出, 函数体不变) 单独合成. 不同簇的图层不覆盖同一像素, 簇内顺序不变, 所以逐像素运算与整块合成相同; 簇外像素在整块输出里本来就是 0

- 正确性: `HXDL_CLUSTERS=1 harness/m2-verify.sh` 把各簇拼回整体包围盒后与博客 wasm 比对, 13/13 逐字节相同 (与整块模式同样 13/13)
- CPU (`hxdl-render-bench`, 10 s @ 30 fps, 热缓存):

| 曲目 / 区间 | 模式 | 每帧均值 | 其中 blend | 合成像素均值 | 单核 |
| --- | --- | --- | --- | --- | --- |
| Bravely You 160-170 s | 整块 | 4.98 ms | 4.17 ms | 1.24 MP | 14.9% |
| | 按簇 | 3.13 ms | 2.35 ms | 0.28 MP | 9.4% |
| 華鳥風月 170-180 s | 整块 | 2.19 ms | 1.87 ms | 0.18 MP | 6.6% |
| | 按簇 | 2.01 ms | 1.68 ms | 0.16 MP | 6.0% |

上下两行相隔很远的曲目收益最大; 剩下的 blend 时间主要是逐图层的混合循环本身, 与包围盒大小无关
