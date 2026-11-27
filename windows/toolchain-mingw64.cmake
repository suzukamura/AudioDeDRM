# SPDX-License-Identifier: GPL-3.0-or-later
# CMake toolchain for cross-compiling AudioDeDRM for Windows x86_64 with the
# Fedora MinGW-w64 toolchain and mingw64-qt6-qtbase.
#
# Required:
#   -DMINGW_ROOT=<prefix>     (contains usr/bin/x86_64-w64-mingw32-g++ and
#                              usr/x86_64-w64-mingw32/sys-root)
#   -DQT_HOST_PATH=<prefix>   (host Qt 6.11.2 tools for moc/rcc/uic)
#   -DCMAKE_PREFIX_PATH=<MINGW_ROOT>/usr/x86_64-w64-mingw32/sys-root/mingw

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

if(NOT DEFINED MINGW_ROOT OR MINGW_ROOT STREQUAL "")
    if(DEFINED ENV{MINGW_ROOT})
        set(MINGW_ROOT "$ENV{MINGW_ROOT}")
    else()
        message(FATAL_ERROR "MINGW_ROOT is not set")
    endif()
endif()

set(MINGW_SYSROOT "${MINGW_ROOT}/usr/x86_64-w64-mingw32/sys-root")
set(MINGW_TARGET_PREFIX "${MINGW_SYSROOT}/mingw")

if(NOT DEFINED MINGW_GCC_VERSION OR MINGW_GCC_VERSION STREQUAL "")
    file(GLOB _mingw_gcc_dirs "${MINGW_ROOT}/usr/libexec/gcc/x86_64-w64-mingw32/*")
    list(GET _mingw_gcc_dirs 0 _mingw_gcc_dir)
    get_filename_component(MINGW_GCC_VERSION "${_mingw_gcc_dir}" NAME)
endif()

set(CMAKE_C_COMPILER "${MINGW_ROOT}/usr/bin/x86_64-w64-mingw32-gcc")
set(CMAKE_CXX_COMPILER "${MINGW_ROOT}/usr/bin/x86_64-w64-mingw32-g++")
set(CMAKE_RC_COMPILER "${MINGW_ROOT}/usr/bin/x86_64-w64-mingw32-windres" CACHE FILEPATH "" FORCE)

set(_mingw_flags
    "-B${MINGW_ROOT}/usr/libexec/gcc/x86_64-w64-mingw32/${MINGW_GCC_VERSION}/ --sysroot=${MINGW_SYSROOT}")
set(CMAKE_C_FLAGS_INIT "${_mingw_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_mingw_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--sysroot=${MINGW_SYSROOT}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "--sysroot=${MINGW_SYSROOT}")

set(CMAKE_FIND_ROOT_PATH "${MINGW_TARGET_PREFIX}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(CMAKE_CROSSCOMPILING_EMULATOR wine)
