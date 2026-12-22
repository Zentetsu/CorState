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

# -----------------------------------------------------------------------------
# Fetch Unity from GitHub — tests only; the library itself has no dependency
# -----------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    Unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.1
    SOURCE_DIR ${FETCHCONTENT_BASE_DIR}/Unity/src
    BINARY_DIR ${FETCHCONTENT_BASE_DIR}/Unity/build
)

FetchContent_MakeAvailable(Unity)

if(NOT TARGET unity)
    add_library(unity ALIAS Unity)
endif()

# Unity leaves a failed test with longjmp. The thread sanitizer of GCC 16 and of clang 23
# crashes in setjmp or longjmp on aarch64, even in a program of three lines. Without
# them, a failed assertion is counted all the same, and the test goes on.
if(SANITIZE_THREAD)
    target_compile_definitions(unity PUBLIC UNITY_EXCLUDE_SETJMP_H)
endif()
