cmake_minimum_required(VERSION 3.25)
project(hx-desk-lyrics VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets)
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

add_executable(hx-desk-lyrics
    src/app/main.cpp
    src/app/cli.cpp
    src/app/cli.h
    src/app/config.cpp
    src/app/config.h
    src/app/controller.cpp
    src/app/controller.h
    src/app/tray.cpp
    src/app/tray.h
)
target_link_libraries(hx-desk-lyrics PRIVATE
    hxdl_output
    hxdl_window
    Qt6::Widgets
    KF6::StatusNotifierItem
)
target_compile_options(hx-desk-lyrics PRIVATE -Wall -Wextra)
target_compile_definitions(hx-desk-lyrics PRIVATE PROJECT_VERSION="${PROJECT_VERSION}")

install(TARGETS hx-desk-lyrics RUNTIME DESTINATION bin)
