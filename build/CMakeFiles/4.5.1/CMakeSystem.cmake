set(CMAKE_HOST_SYSTEM "Linux-7.3.8-1-cachyos-eac")
set(CMAKE_HOST_SYSTEM_NAME "Linux")
set(CMAKE_HOST_SYSTEM_VERSION "7.3.8-1-cachyos-eac")
set(CMAKE_HOST_SYSTEM_PROCESSOR "x86_64")

set(_CMAKE_INPUT_TOOLCHAIN_FILE [==[/home/superuser/esp-idf/tools/cmake/toolchain-esp32.cmake]==])
set(_CMAKE_SYSTEM_TOOLCHAIN_FILE "/home/superuser/projects_archive/esp32/esp32wrover-speaker/build/toolchain/toolchain-esp32.cmake")
include("${_CMAKE_SYSTEM_TOOLCHAIN_FILE}")

set(CMAKE_SYSTEM "Generic")
set(CMAKE_SYSTEM_NAME "Generic")
set(CMAKE_SYSTEM_VERSION "")
set(CMAKE_SYSTEM_PROCESSOR "")

set(CMAKE_CROSSCOMPILING "TRUE")

set(CMAKE_SYSTEM_LOADED 1)
