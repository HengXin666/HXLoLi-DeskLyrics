#!/usr/bin/env bash
# 打 AppImage: cmake install 到 AppDir, linuxdeploy (+ qt 插件) 收 Qt 与系统库, 补 layer-shell 与 wayland 插件
# 用法: tools/package-appimage.sh   产物在 build/HXLoLi_Music-<版本>-x86_64.AppImage
# 注意: AppImage 只能在 glibc 不旧于打包机的发行版上运行 (在 Arch 上打的要求较新的系统)
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$ROOT/build
APPDIR=$BUILD/AppDir
TOOLS=${HXDL_APPIMAGE_TOOLS:-$HOME/.cache/hx-desk-lyrics-build}
QT_PLUGINS=$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null || echo /usr/lib/qt6/plugins)

mkdir -p "$TOOLS"
for t in linuxdeploy/linuxdeploy linuxdeploy/linuxdeploy-plugin-qt AppImage/appimagetool; do
    f=$TOOLS/${t#*/}-x86_64.AppImage
    if [ ! -s "$f" ]; then
        curl -sSfL -o "$f" "https://github.com/$t/releases/download/continuous/${t#*/}-x86_64.AppImage"
        chmod +x "$f"
    fi
done

cmake --build "$BUILD"
VERSION=$(grep -oP 'project\(hx-desk-lyrics VERSION \K[0-9.]+' "$ROOT/CMakeLists.txt")
rm -rf "$APPDIR"
DESTDIR=$APPDIR cmake --install "$BUILD" --prefix /usr >/dev/null

# linuxdeploy-plugin-qt 不认识 layer-shell 的 shell integration 插件, 也不带 Wayland 的 EGL 集成 (QML 要用),
# 自己放进去, 依赖交给 linuxdeploy 收
for d in wayland-shell-integration/liblayer-shell.so wayland-graphics-integration-client/libqt-plugin-wayland-egl.so; do
    mkdir -p "$APPDIR/usr/plugins/$(dirname "$d")"
    cp "$QT_PLUGINS/$d" "$APPDIR/usr/plugins/$d"
done

export PATH=$TOOLS:$PATH
export QMAKE=${QMAKE:-qmake6}
export QML_SOURCES_PATHS=$ROOT/src/ui
export EXTRA_PLATFORM_PLUGINS="libqwayland.so;libqxcb.so"
export EXTRA_QT_MODULES="svg;waylandclient"
OUTPUT=$BUILD/HXLoLi_Music-$VERSION-x86_64.AppImage
export APPIMAGE_EXTRACT_AND_RUN=1
# linuxdeploy 自带的 strip 认不出 Arch 库的 .relr.dyn 段
export NO_STRIP=1
cd "$BUILD"
LD=("$TOOLS/linuxdeploy-x86_64.AppImage" --appdir "$APPDIR"
    --desktop-file "$APPDIR/usr/share/applications/hx-desk-lyrics.desktop"
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/hx-desk-lyrics.png")
"${LD[@]}" --deploy-deps-only "$APPDIR/usr/plugins/wayland-shell-integration" \
    --deploy-deps-only "$APPDIR/usr/plugins/wayland-graphics-integration-client" --plugin qt
python3 "$ROOT/tools/appimage-prune.py" "$APPDIR"
rm -f "$APPDIR/AppRun"
install -m 755 "$ROOT/assets/AppRun" "$APPDIR/AppRun"
# 直接用 appimagetool 打包: 再跑一次 linuxdeploy 会重新 patchelf, 把换回的原件又写坏
"$TOOLS/appimagetool-x86_64.AppImage" --no-appstream "$APPDIR" "$OUTPUT" >/dev/null
ls -la "$OUTPUT"
