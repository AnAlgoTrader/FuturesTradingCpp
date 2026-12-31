cmake_minimum_required(VERSION 3.20)
project(FuturesTradingCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Photino.Native shared library (prebuilt; shipped with Photino.NET nuget)
set(PHOTINO_NATIVE_SO "${CMAKE_SOURCE_DIR}/../FuturesTrading/FootPrintTrader/bin/Debug/net10.0/runtimes/linux-x64/native/Photino.Native.so")
if(NOT EXISTS "${PHOTINO_NATIVE_SO}")
  message(FATAL_ERROR "Photino.Native.so not found at ${PHOTINO_NATIVE_SO}")
endif()

add_executable(FootPrintTraderCpp
  src/main.cpp
  src/Photino.cpp
)

target_include_directories(FootPrintTraderCpp PRIVATE ${CMAKE_SOURCE_DIR}/src)

# The library filename contains a dot ("Photino.Native.so"), which makes CMake's
# -l name handling unreliable. Link using -l:filename.
get_filename_component(PHOTINO_NATIVE_DIR "${PHOTINO_NATIVE_SO}" DIRECTORY)
get_filename_component(PHOTINO_NATIVE_NAME "${PHOTINO_NATIVE_SO}" NAME)
target_link_directories(FootPrintTraderCpp PRIVATE "${PHOTINO_NATIVE_DIR}")
target_link_libraries(FootPrintTraderCpp PRIVATE
  "-l:${PHOTINO_NATIVE_NAME}"
  pthread
  dl
)

# Make runtime lookup find Photino.Native.so next to the executable.
set_target_properties(FootPrintTraderCpp PROPERTIES
  BUILD_RPATH "$ORIGIN;${PHOTINO_NATIVE_DIR}"
)

# Copy runtime assets next to the executable.
set(FUTURES_TRADING_WWWROOT "${CMAKE_SOURCE_DIR}/wwwroot")
add_custom_command(TARGET FootPrintTraderCpp POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${PHOTINO_NATIVE_SO}"
    "$<TARGET_FILE_DIR:FootPrintTraderCpp>/Photino.Native.so"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${FUTURES_TRADING_WWWROOT}"
    "$<TARGET_FILE_DIR:FootPrintTraderCpp>/wwwroot"
)
