# render/: fork 的 libass (VSFilterMod 魔改 0.17.0) + renderBlend 原生构建.
# 可独立配置 (cmake -S render -B build), 也可被顶层 add_subdirectory(render).
cmake_minimum_required(VERSION 3.25)
project(hxdl_render LANGUAGES C CXX)

option(HXDL_RENDER_TOOLS "构建 hxdl-render-frame / hxdl-render-bench" ON)

# 依赖来源:
#   HXDL_DEPS_PREFIX 指向 deps/build-fork-deps.sh 的安装前缀 -> 用 fork lib/ 同版本源码静态编译的依赖 (与 wasm 一致, 默认推荐)
#   留空 -> 用系统 freetype/fribidi/harfbuzz/fontconfig (版本不同, 与博客不能逐字节一致)
# 两种都不链 libunibreak (wasm 构建里没有)
set(HXDL_DEPS_PREFIX "" CACHE PATH "build-fork-deps.sh 的安装前缀; 空 = 系统库")
find_package(PkgConfig REQUIRED)
if(HXDL_DEPS_PREFIX)
    set(ENV{PKG_CONFIG_LIBDIR} "${HXDL_DEPS_PREFIX}/lib/pkgconfig:${HXDL_DEPS_PREFIX}/share/pkgconfig")
    set(ENV{PKG_CONFIG_PATH} "")
    pkg_check_modules(HXDL_ASS_DEPS REQUIRED freetype2 fribidi harfbuzz fontconfig)
    add_library(hxdl_ass_deps INTERFACE)
    target_include_directories(hxdl_ass_deps INTERFACE ${HXDL_ASS_DEPS_STATIC_INCLUDE_DIRS})
    # freetype <-> harfbuzz 互相引用, 用 group 包住; harfbuzz 需要 libstdc++
    # 只取库名与库目录 (.pc 里的 -R 之类链接器选项 gcc 不认)
    target_link_directories(hxdl_ass_deps INTERFACE ${HXDL_ASS_DEPS_STATIC_LIBRARY_DIRS})
    target_link_libraries(hxdl_ass_deps INTERFACE
        -Wl,--start-group ${HXDL_ASS_DEPS_STATIC_LIBRARIES} -Wl,--end-group stdc++ m)
    message(STATUS "hxdl_render: fork 依赖 ${HXDL_DEPS_PREFIX} (freetype ${HXDL_ASS_DEPS_freetype2_VERSION}, harfbuzz ${HXDL_ASS_DEPS_harfbuzz_VERSION}, fontconfig ${HXDL_ASS_DEPS_fontconfig_VERSION})")
else()
    pkg_check_modules(HXDL_ASS_DEPS REQUIRED IMPORTED_TARGET freetype2 fribidi harfbuzz fontconfig)
    add_library(hxdl_ass_deps INTERFACE)
    target_link_libraries(hxdl_ass_deps INTERFACE PkgConfig::HXDL_ASS_DEPS m)
    message(WARNING "hxdl_render: 使用系统依赖, 渲染结果与博客 wasm 不保证逐字节一致")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---- fork libass ----
set(HXDL_LIBASS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/libass)
set(HXDL_LIBASS_SOURCES
    ass.c ass_bitmap.c ass_blur.c ass_cache.c ass_drawing.c ass_filesystem.c ass_font.c
    ass_fontconfig.c ass_fontselect.c ass_library.c ass_outline.c ass_parse.c ass_rasterizer.c
    ass_rasterizer_c.c ass_render_api.c ass_render.c ass_shaper.c ass_string.c ass_strtod.c ass_utils.c)
list(TRANSFORM HXDL_LIBASS_SOURCES PREPEND ${HXDL_LIBASS_DIR}/)

# 公开头文件放在 <build>/include/ass/ 下, 与 octopus 的 #include <ass/ass.h> 对上
set(HXDL_ASS_INC ${CMAKE_CURRENT_BINARY_DIR}/include)
file(MAKE_DIRECTORY ${HXDL_ASS_INC}/ass)
configure_file(${HXDL_LIBASS_DIR}/ass.h ${HXDL_ASS_INC}/ass/ass.h COPYONLY)
configure_file(${HXDL_LIBASS_DIR}/ass_types.h ${HXDL_ASS_INC}/ass/ass_types.h COPYONLY)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/libass_config.h ${CMAKE_CURRENT_BINARY_DIR}/libass_private/config.h COPYONLY)

# musl qsort: wasm 里 libass/fontconfig 用的就是它; glibc qsort 对相等元素排序不同, 会改字体兜底顺序与碰撞处理
add_library(hxdl_libass STATIC ${HXDL_LIBASS_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/musl_qsort/qsort.c)
set_target_properties(hxdl_libass PROPERTIES C_STANDARD 99 C_EXTENSIONS ON POSITION_INDEPENDENT_CODE ON)
target_include_directories(hxdl_libass
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/libass_private ${HXDL_LIBASS_DIR}
    PUBLIC ${HXDL_ASS_INC})
target_compile_definitions(hxdl_libass PRIVATE _GNU_SOURCE qsort=hxdl_musl_qsort)
# 精度: 不开 fast-math, 不做浮点收缩 (wasm 无 FMA 收缩), 与 --disable-asm 一致只用 C 光栅器
target_compile_options(hxdl_libass PRIVATE -fno-fast-math -ffp-contract=off -w)
target_link_libraries(hxdl_libass PUBLIC hxdl_ass_deps)

# ---- renderBlend ----
# blend.cpp 由 tools/gen_blend.py 从 third_party/octopus/SubtitleOctopus.cpp 生成并入库 (逐字保留合成逻辑);
# 改 fork 源码后重跑: python3 tools/gen_blend.py third_party/octopus/SubtitleOctopus.cpp blend.cpp
add_library(hxdl_render STATIC blend.cpp fontset.cpp)
set_target_properties(hxdl_render PROPERTIES CXX_STANDARD 20 POSITION_INDEPENDENT_CODE ON)
target_include_directories(hxdl_render
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/octopus)
target_compile_options(hxdl_render PRIVATE -fno-fast-math -ffp-contract=off)
set_source_files_properties(blend.cpp PROPERTIES COMPILE_OPTIONS "-w")
target_link_libraries(hxdl_render PUBLIC hxdl_libass)

if(HXDL_RENDER_TOOLS)
    add_executable(hxdl-render-frame tools/render_frame.cpp)
    target_include_directories(hxdl-render-frame PRIVATE third_party/stb)
    set_target_properties(hxdl-render-frame PROPERTIES CXX_STANDARD 20)
    target_link_libraries(hxdl-render-frame PRIVATE hxdl_render)

    add_executable(hxdl-render-bench tools/render_bench.cpp)
    set_target_properties(hxdl-render-bench PROPERTIES CXX_STANDARD 20)
    target_link_libraries(hxdl-render-bench PRIVATE hxdl_render)
endif()
