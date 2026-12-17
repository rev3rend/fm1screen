# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 R. Luke DuBois
# fm1screen: a Max package. Builds externals/fm1.screen~.mxo (macOS, Apple silicon + Intel) or .mxe64 (Windows).
#   cmake -B build -S . && cmake --build build --config Release
cmake_minimum_required(VERSION 3.19)
if (APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif ()
project(fm1screen C)

set(C74_SDK_BASE "${CMAKE_CURRENT_SOURCE_DIR}/max-sdk-base")
if (NOT EXISTS "${C74_SDK_BASE}/script/max-pretarget.cmake")
    message(FATAL_ERROR "max-sdk-base is missing: git submodule update --init")
endif ()
set(C74_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/externals")
set(AUTHOR_DOMAIN "io.github.rev3rend")
set(BUNDLE_IDENTIFIER "fm1screen")

add_subdirectory(source/projects/fm1.screen~)
