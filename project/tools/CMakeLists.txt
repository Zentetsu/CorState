# File: CMakeLists.txt
# Created Date: Thursday, December 26th 2024, 6:19:44 pm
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

include(GNUInstallDirs)

# -----------------------------------------------------------------------------
# Code generation: cs_generate
#
# The explicit command that creates the missing functions of a machine (B20).
# Links the static library, whose loader reads the machine. Everything but main is
# in a library of its own, for the tests.
# -----------------------------------------------------------------------------
add_library(corstate_generator STATIC
    cs_generate/util.c
    cs_generate/paths.c
    cs_generate/text_file.c
    cs_generate/machine_file.c
    cs_generate/tokenizer.c
    cs_generate/scanner.c
    cs_generate/label.c
    cs_generate/completion.c
    cs_generate/sources.c
    cs_generate/variable.c
    cs_generate/generator.c
    cs_generate/diff.c
    cs_generate/conversion.c
)

target_include_directories(corstate_generator PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cs_generate)
target_link_libraries(corstate_generator PUBLIC corstate_static)

add_executable(cs_generate cs_generate/main.c)
target_link_libraries(cs_generate PRIVATE corstate_generator)

target_compile_definitions(cs_generate PRIVATE
    CS_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    CS_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    CS_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

install(TARGETS cs_generate
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
