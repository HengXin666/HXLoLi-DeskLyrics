cmake_minimum_required(VERSION 3.25)
project(hx-desk-lyrics VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Widgets Network DBus WebSockets Multimedia Qml Quick QuickControls2 Svg)
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)
find_package(ZLIB REQUIRED)
find_package(LayerShellQt 6 REQUIRED)
find_package(KF6StatusNotifierItem 6 REQUIRED)

add_library(hxdl_output STATIC
    src/output/output_identity.cpp
    src/output/output_identity.h
)
target_include_directories(hxdl_output PUBLIC src)
target_link_libraries(hxdl_output PUBLIC Qt6::Gui)

add_library(hxdl_window STATIC
    src/window/overlay_hub.cpp
    src/window/overlay_hub.h
    src/window/overlay_window.cpp
    src/window/overlay_window.h
)
target_include_directories(hxdl_window PUBLIC src)
target_link_libraries(hxdl_window PUBLIC Qt6::Gui Qt6::Svg LayerShellQt::Interface)

# 渲染: fork libass + renderBlend (见 render/RESULTS.md); 需要 -DHXDL_DEPS_PREFIX=<build-fork-deps.sh 的前缀> 才与博客逐字节一致
set(HXDL_RENDER_TOOLS OFF CACHE BOOL "")
add_subdirectory(render)

add_library(hxdl_lyrics STATIC
    src/bridge/protocol.cpp
    src/bridge/protocol.h
    src/bridge/bridge_server.cpp
    src/bridge/bridge_server.h
    src/sync/playback_clock.cpp
    src/sync/playback_clock.h
    src/assets/fetcher.cpp
    src/assets/fetcher.h
    src/assets/track_loader.cpp
    src/assets/track_loader.h
    src/lyrics/crop.cpp
    src/lyrics/crop.h
    src/lyrics/render_worker.cpp
    src/lyrics/render_worker.h
)
target_include_directories(hxdl_lyrics PUBLIC src)
target_link_libraries(hxdl_lyrics PUBLIC Qt6::Gui Qt6::Network Qt6::WebSockets ZLIB::ZLIB hxdl_render)

add_library(hxdl_player STATIC
    src/library/library.cpp
    src/library/library.h
    src/player/player.cpp
    src/player/player.h
    src/player/level_meter.cpp
    src/player/level_meter.h
    src/ui/track_model.cpp
    src/ui/track_model.h
)
target_include_directories(hxdl_player PUBLIC src)
# 本地歌曲的标签与内嵌封面
find_package(taglib 2 REQUIRED)
target_link_libraries(hxdl_player PUBLIC hxdl_lyrics Qt6::Multimedia Qt6::Network TagLib::tag)
target_compile_options(hxdl_player PRIVATE -Wall -Wextra)

add_executable(hx-desk-lyrics
    src/app/main.cpp
    src/app/app.cpp
    src/app/app.h
    src/app/cli.cpp
    src/app/cli.h
    src/app/config.cpp
    src/app/config.h
    src/app/controller.cpp
    src/app/controller.h
    src/app/lyrics_session.cpp
    src/app/lyrics_session.h
    src/app/tray.cpp
    src/app/tray.h
    src/mpris/mpris.cpp
    src/mpris/mpris.h
    src/mpris/adaptors.cpp
    src/mpris/adaptors.h
    src/ui/perf_monitor.cpp
    src/ui/perf_monitor.h
    src/ui/cache_info.cpp
    src/ui/cache_info.h
)

# 主窗口 (QML), 资源前缀 qrc:/qt/qml/HxMusic/
set_source_files_properties(src/ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(hx-desk-lyrics
    URI HxMusic
    VERSION 1.0
    QML_FILES
        src/ui/Main.qml
        src/ui/Theme.qml
        src/ui/IconButton.qml
        src/ui/ThinSlider.qml
        src/ui/ToolTipLite.qml
        src/ui/AboutDialog.qml
        src/ui/TitleBar.qml
        src/ui/TrackRow.qml
        src/ui/NowPlaying.qml
        src/ui/NavItem.qml
        src/ui/Cover.qml
        src/ui/Badge.qml
        src/ui/PlayerBar.qml
        src/ui/PerfPage.qml
        src/ui/Sparkline.qml
        src/ui/FolderPicker.qml
        src/ui/SortMenu.qml
        src/ui/MarqueeText.qml
)
# 图标由 tools/make-icons.py 从博客 logo 生成
qt_add_resources(hx-desk-lyrics "icons"
    PREFIX "/icons"
    BASE assets/icons
    FILES assets/icons/hx-desk-lyrics.png
)
# 浮窗控制条图标, 取自 HX-Music (HX-Music-Client/resources/icons)
qt_add_resources(hx-desk-lyrics "overlay-icons"
    PREFIX "/overlay"
    BASE assets/overlay
    FILES
        assets/overlay/previous.svg assets/overlay/play.svg assets/overlay/pause.svg assets/overlay/next.svg
        assets/overlay/reset.svg assets/overlay/back.svg assets/overlay/enter.svg assets/overlay/lock.svg
        assets/overlay/unlock.svg assets/overlay/center.svg assets/overlay/up.svg assets/overlay/restore.svg
        assets/overlay/close.svg
)

target_link_libraries(hx-desk-lyrics PRIVATE
    hxdl_output
    hxdl_window
    hxdl_lyrics
    hxdl_player
    Qt6::Widgets
    Qt6::DBus
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    KF6::StatusNotifierItem
)
target_compile_options(hx-desk-lyrics PRIVATE -Wall -Wextra)
target_compile_options(hxdl_lyrics PRIVATE -Wall -Wextra)
# fork 的 fontconfig/freetype/harfbuzz 静态库不导出: Qt 自己用系统的那份, 两边互不串
target_link_options(hx-desk-lyrics PRIVATE -Wl,--exclude-libs,ALL)
target_compile_definitions(hx-desk-lyrics PRIVATE PROJECT_VERSION="${PROJECT_VERSION}")

install(TARGETS hx-desk-lyrics RUNTIME DESTINATION bin)
install(FILES assets/hx-desk-lyrics.desktop DESTINATION share/applications)
install(DIRECTORY assets/icons/hicolor DESTINATION share/icons)
