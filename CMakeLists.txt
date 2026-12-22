# File: CMakeLists.txt
# Created Date: Thursday, December 26th 2024, 6:19:44 pm
# Author: Zentetsu
#
# ----
#
# Last Modified: Tue Dec 22 2026
# Modified By: Zentetsu
#
# ----
#
# Project: CorState
# Copyright (c) 2024 Zentetsu
#
# ----
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.
#
# ----
# HISTORY:
# Date      	By	Comments
# ----------	---	---------------------------------------------------------

cmake_minimum_required(VERSION 3.15)
project(CorState
    VERSION 2.0.0
    DESCRIPTION "Lightweight and versatile state machine library"
    LANGUAGES C
)

# -----------------------------------------------------------------------------
# Standards and global settings
# -----------------------------------------------------------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# -----------------------------------------------------------------------------
# Options
# -----------------------------------------------------------------------------
option(BUILD_TESTS  "Build test suite (fetches Unity)"      OFF)
option(BUILD_TOOLS  "Build the generateStateMachine tool"   OFF)

# -----------------------------------------------------------------------------
# Platform detection
# -----------------------------------------------------------------------------
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_compile_definitions(_POSIX_C_SOURCE=200809L)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    add_compile_definitions(_DARWIN_C_SOURCE)
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

# -----------------------------------------------------------------------------
# Compiler warnings
# -----------------------------------------------------------------------------
add_compile_options(
    -Wall
    -Wextra
    -Wpedantic
    -Wno-unused-parameter
    -Wshadow
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    # -fno-sanitize-recover=all: UBSan stops the program at its first report, so that a test fails.
    add_compile_options(-g -O0 -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
else()
    add_compile_options(-O2)
endif()

# -----------------------------------------------------------------------------
# Project structure
# -----------------------------------------------------------------------------
add_subdirectory(project)

# -----------------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------------
if(BUILD_TESTS)
    enable_testing()
    # The library is C. The tests also use it from C++, unless no C++ compiler is installed
    include(CheckLanguage)
    check_language(CXX)
    if(CMAKE_CXX_COMPILER)
        enable_language(CXX)
        set(CS_CXX_TESTS "ON")
    else()
        set(CS_CXX_TESTS "SKIPPED, no C++ compiler found: the use from C++ is not tested")
    endif()
    add_subdirectory(dependencies)
    add_subdirectory(project/tests)
endif()

# -----------------------------------------------------------------------------
# Summary
# -----------------------------------------------------------------------------
message(STATUS "")
message(STATUS "CorState v${PROJECT_VERSION}")
message(STATUS "  Build type        : ${CMAKE_BUILD_TYPE}")
message(STATUS "  Platform          : ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Build tests       : ${BUILD_TESTS}")
if(BUILD_TESTS)
    message(STATUS "  C++ tests         : ${CS_CXX_TESTS}")
endif()
message(STATUS "  Build tools       : ${BUILD_TOOLS}")
message(STATUS "")
