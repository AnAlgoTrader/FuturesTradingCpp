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

# Footprint logic: no GTK, so it can be tested on its own.
add_library(footprint STATIC
    src/footprint/Analyzer.cpp
    src/footprint/Classifier.cpp
    src/footprint/RenderBuilder.cpp
    src/footprint/SignalDetector.cpp)
target_include_directories(footprint PUBLIC src)
target_include_directories(footprint SYSTEM PUBLIC ${PHOTINO_DIR}) # json.hpp
target_compile_options(footprint PRIVATE -Wall -Wextra)

# The IB client, pinned to one commit.
FetchContent_Declare(ibclient
    GIT_REPOSITORY https://github.com/AnAlgoTrader/Ib.Cpp.Api.Client.git
    GIT_TAG 29fe9d59ab9fa22e57d0ae8328877c12ed0b6dc7
    SOURCE_SUBDIR Ib.Cpp.Api.Client)
FetchContent_MakeAvailable(ibclient)

# Market data from TWS / IB Gateway.
add_library(market STATIC src/market/LiveFeed.cpp)
target_include_directories(market PUBLIC src)
target_link_libraries(market PUBLIC footprint ib_client)
target_compile_options(market PRIVATE -Wall -Wextra)

add_executable(FootPrintTrader
    src/main.cpp
    src/app/Publisher.cpp
    src/ui/WindowManager.cpp
    src/demo/DemoFeed.cpp)
target_include_directories(FootPrintTrader PRIVATE src)
target_link_libraries(FootPrintTrader PRIVATE photino footprint market)
target_compile_options(FootPrintTrader PRIVATE -Wall -Wextra)

add_custom_target(wwwroot ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/wwwroot $<TARGET_FILE_DIR:FootPrintTrader>/wwwroot)
add_dependencies(FootPrintTrader wwwroot)

# Checks the port against output recorded from the original C# code.
enable_testing()
add_executable(FootprintReplay tests/Replay.cpp)
target_link_libraries(FootprintReplay PRIVATE footprint)
add_test(NAME footprint_matches_csharp
    COMMAND FootprintReplay ticks.txt 3600000 expected.jsonl
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/tests/data)
set_tests_properties(footprint_matches_csharp PROPERTIES ENVIRONMENT TZ=UTC)

# Runs the live feed against the client's in-process fake TWS.
add_executable(LiveFeedTest tests/LiveFeedTest.cpp)
target_include_directories(LiveFeedTest PRIVATE ${ibclient_SOURCE_DIR}/Ib.Cpp.Api.Client/tests)
target_link_libraries(LiveFeedTest PRIVATE market)
add_test(NAME live_feed COMMAND LiveFeedTest)
set_tests_properties(live_feed PROPERTIES TIMEOUT 60)
