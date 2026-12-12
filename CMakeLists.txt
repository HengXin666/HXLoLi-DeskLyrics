cmake_minimum_required(VERSION 3.25)
project(hx-desk-lyrics VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets Network WebSockets)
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
    src/window/overlay_window.cpp
    src/window/overlay_window.h
)
target_include_directories(hxdl_window PUBLIC src)
target_link_libraries(hxdl_window PUBLIC Qt6::Gui LayerShellQt::Interface)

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

add_executable(hx-desk-lyrics
    src/app/main.cpp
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
)
target_link_libraries(hx-desk-lyrics PRIVATE
    hxdl_output
    hxdl_window
    hxdl_lyrics
    Qt6::Widgets
    KF6::StatusNotifierItem
)
target_compile_options(hx-desk-lyrics PRIVATE -Wall -Wextra)
target_compile_options(hxdl_lyrics PRIVATE -Wall -Wextra)
# fork 的 fontconfig/freetype/harfbuzz 静态库不导出: Qt 自己用系统的那份, 两边互不串
target_link_options(hx-desk-lyrics PRIVATE -Wl,--exclude-libs,ALL)
target_compile_definitions(hx-desk-lyrics PRIVATE PROJECT_VERSION="${PROJECT_VERSION}")

install(TARGETS hx-desk-lyrics RUNTIME DESTINATION bin)
