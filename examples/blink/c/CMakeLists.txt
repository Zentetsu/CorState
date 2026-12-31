# File: CMakeLists.txt
# Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
# Author: Zentetsu
#
# ----
#
# Last Modified: Thu Dec 31 2026
# Modified By: Zentetsu
#
# ----
#
# Project: CorState
# Copyright (c) 2026 Zentetsu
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

# The example in C, with a CorState that is installed:
#
#   cmake -B build && cmake --build build && ./build/blink
#
# blink_live is the same machine, whose trace is saved while it runs.

cmake_minimum_required(VERSION 3.15)
project(blink LANGUAGES C)

find_package(CorState REQUIRED)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

add_executable(blink main.c blink.c)
target_link_libraries(blink PRIVATE CorState::CorState)

add_executable(blink_live main_live.c blink.c)
target_link_libraries(blink_live PRIVATE CorState::CorState Threads::Threads)
