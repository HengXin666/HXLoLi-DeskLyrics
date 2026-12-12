#!/usr/bin/env bash
# 用 fork (HengXin666/JavascriptSubtitlesOctopus) lib/ 下与 wasm 同一份源码, 按其 Makefile 的开关原生静态编译依赖:
#   fribidi 1.0.12, expat, brotli, freetype 2.12.1 (两遍: 先无 hb, 再带 hb), harfbuzz 5.3.1 (-DHB_NO_MT), fontconfig 2.14.1
# 与 wasm 构建的区别只有: 目标平台 (x86-64 gcc), 关掉 emscripten 环境里本来就没有的可选依赖 (glib/icu/zlib/png...).
#
# 用法: [FROM=freetype2|fontconfig] build-fork-deps.sh <fork 仓库根> <安装前缀>
# 之后: cmake -S render -B build -DHXDL_DEPS_PREFIX=<安装前缀>
set -euo pipefail

FORK=$(realpath "$1")
PREFIX=$(realpath -m "$2")
SRC="$FORK/lib"
WORK="$PREFIX/_build"
JOBS=$(nproc)
mkdir -p "$PREFIX" "$WORK"

# HXDL_DEPS_CFLAGS 可追加开关 (如 -m32 做 ILP32 对照实验)
export CFLAGS="-O3 -fPIC -fno-fast-math -ffp-contract=off ${HXDL_DEPS_CFLAGS:-}"
export LDFLAGS="${HXDL_DEPS_CFLAGS:-}"
export CXXFLAGS="$CFLAGS"
# 只看前缀里的 .pc, 不让系统的 freetype/harfbuzz 混进来
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig:$PREFIX/share/pkgconfig"
export PKG_CONFIG_PATH=""
export PATH="$PREFIX/tools/bin:$PATH"
CONF=(--prefix="$PREFIX" --enable-static --disable-shared)

log() { printf '\n==== %s ====\n' "$*"; }
fresh() { rm -rf "$WORK/$1"; cp -r "$SRC/$1" "$WORK/$1"; }

# gperf (fontconfig 生成 fcobjshash.h 需要; 系统没有时从 GNU 源码编一个, ~1 MB)
if ! command -v gperf >/dev/null; then
    log gperf
    cd "$WORK"
    curl -fsSL https://ftp.gnu.org/pub/gnu/gperf/gperf-3.1.tar.gz | tar xz
    cd gperf-3.1 && ./configure --prefix="$PREFIX/tools" >/dev/null && make -j"$JOBS" >/dev/null && make install >/dev/null
fi

FROM=${FROM:-all}
if [ "$FROM" = all ]; then
log fribidi
fresh fribidi
cd "$WORK/fribidi" && NOCONFIGURE=1 ./autogen.sh >/dev/null
./configure "${CONF[@]}" --disable-debug >/dev/null
make -C lib -j"$JOBS" fribidi-unicode-version.h >/dev/null
make -C lib -j"$JOBS" install >/dev/null
make install-pkgconfigDATA >/dev/null

log expat
rm -rf "$WORK/expat" && mkdir -p "$WORK/expat" && cd "$WORK/expat"
cmake -S "$SRC/expat/expat" -B . -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DEXPAT_BUILD_DOCS=off -DEXPAT_SHARED_LIBS=off \
    -DEXPAT_BUILD_EXAMPLES=off -DEXPAT_BUILD_FUZZERS=off -DEXPAT_BUILD_TESTS=off -DEXPAT_BUILD_TOOLS=off >/dev/null
make -j"$JOBS" install >/dev/null

log brotli
fresh brotli
cd "$WORK/brotli"
cmake -S . -B _b -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBROTLI_DISABLE_TESTS=ON >/dev/null
make -C _b -j"$JOBS" install >/dev/null
cd "$PREFIX/lib"
for lib in *-static.a; do [ -e "$lib" ] && mv "$lib" "${lib%-static.a}.a"; done
rm -f libbrotli*.so*  # 只要静态库, 免得链接时挑中 .so
# brotli 的 cmake 在 BUILD_SHARED_LIBS=OFF 时 .pc 仍可能写 -lbrotlicommon, 与上面改名一致即可
cd - >/dev/null

FT_NOEXTRA=(--with-brotli=yes --without-zlib --without-bzip2 --without-png)

log "freetype (无 harfbuzz)"
fresh freetype
cd "$WORK/freetype" && NOCONFIGURE=1 ./autogen.sh >/dev/null
mkdir -p build_hb && cd build_hb
../configure --prefix="$WORK/freetype/build_hb/dist_hb" --enable-static --disable-shared \
    "${FT_NOEXTRA[@]}" --without-harfbuzz >/dev/null
make -j"$JOBS" install >/dev/null

log harfbuzz
fresh harfbuzz
cd "$WORK/harfbuzz" && NOCONFIGURE=1 ./autogen.sh >/dev/null
PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:$WORK/freetype/build_hb/dist_hb/lib/pkgconfig" \
CFLAGS="-DHB_NO_MT $CFLAGS -Wno-error" CXXFLAGS="-DHB_NO_MT $CFLAGS -Wno-error" \
    ./configure "${CONF[@]}" --with-freetype --without-glib --without-gobject --without-cairo \
    --without-icu --without-graphite2 --without-chafa --without-uniscribe --without-directwrite \
    --without-coretext >/dev/null
cd src && make -j"$JOBS" install-libLTLIBRARIES install-pkgincludeHEADERS install-pkgconfigDATA >/dev/null

fi
if [ "$FROM" = all ] || [ "$FROM" = freetype2 ]; then  # FROM=fontconfig 跳过
log "freetype (带 harfbuzz)"
cd "$WORK/freetype"
# 最终的 freetype 同样换 musl qsort (ftbase/truetype/type1 里有 qsort)
PKG_CONFIG_LIBDIR="$PKG_CONFIG_LIBDIR:$WORK/freetype/build_hb/dist_hb/lib/pkgconfig" CPPFLAGS="-Dqsort=hxdl_musl_qsort" \
    ./configure "${CONF[@]}" "${FT_NOEXTRA[@]}" --with-harfbuzz >/dev/null
make clean >/dev/null
make -j"$JOBS" install >/dev/null

fi
log fontconfig
fresh fontconfig
cd "$WORK/fontconfig" && NOCONFIGURE=1 ./autogen.sh >/dev/null
# qsort 换成 musl 的实现 (见 third_party/musl_qsort/qsort.c): FcFontSort 等遇到同分时的顺序与 wasm 一致.
# 符号 hxdl_musl_qsort 由 render 的 hxdl_libass 提供.
CPPFLAGS="-Dqsort=hxdl_musl_qsort" \
    ./configure "${CONF[@]}" --disable-docs --disable-nls --disable-cache-build --with-default-fonts=/fonts >/dev/null
make -C src -j"$JOBS" install >/dev/null
make -C fontconfig install >/dev/null
make install-pkgconfigDATA >/dev/null

log 完成
pkg-config --modversion freetype2 fribidi harfbuzz fontconfig
ls "$PREFIX/lib"/*.a
