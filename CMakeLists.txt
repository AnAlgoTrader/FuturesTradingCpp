cmake_minimum_required(VERSION 3.24)
project(FuturesTradingCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Only Linux is supported.")
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(UI REQUIRED IMPORTED_TARGET gtk+-3.0 webkit2gtk-4.1 libnotify x11)
find_package(Threads REQUIRED)

# Photino.Native, the C++ library underneath Photino.NET, pinned to one commit.
include(FetchContent)
FetchContent_Declare(photino
    GIT_REPOSITORY https://github.com/tryphotino/photino.Native.git
    GIT_TAG e096ddab4d96b256e2c79a5a6ad6fd2559e1887c)
FetchContent_MakeAvailable(photino)

set(PHOTINO_DIR ${photino_SOURCE_DIR}/Photino.Native)
add_library(photino STATIC
    ${PHOTINO_DIR}/Exports.cpp
    ${PHOTINO_DIR}/Photino.Linux.cpp
    ${PHOTINO_DIR}/Photino.Linux.Dialog.cpp)
target_include_directories(photino SYSTEM PUBLIC ${PHOTINO_DIR})
target_link_libraries(photino PUBLIC PkgConfig::UI Threads::Threads)
target_compile_options(photino PRIVATE -w)

add_executable(FootPrintTrader
    src/main.cpp
    src/ui/WindowManager.cpp
    src/demo/DemoFeed.cpp)
target_include_directories(FootPrintTrader PRIVATE src)
target_link_libraries(FootPrintTrader PRIVATE photino)
target_compile_options(FootPrintTrader PRIVATE -Wall -Wextra)

add_custom_target(wwwroot ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/wwwroot $<TARGET_FILE_DIR:FootPrintTrader>/wwwroot)
add_dependencies(FootPrintTrader wwwroot)
