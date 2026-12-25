# File: CMakeLists.txt
# Created Date: Thursday, December 26th 2024, 6:19:44 pm
# Author: Zentetsu
#
# ----
#
# Last Modified: Fri Dec 25 2026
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
# Code generation: generateStateMachine
#
# The explicit command that creates the missing functions of a machine (B20).
# Links the static library, whose loader reads the machine. Everything but main is
# in a library of its own, for the tests.
# -----------------------------------------------------------------------------
add_library(corstate_generator STATIC
    generateStateMachine/util.c
    generateStateMachine/paths.c
    generateStateMachine/textFile.c
    generateStateMachine/machineFile.c
    generateStateMachine/tokenizer.c
    generateStateMachine/scanner.c
    generateStateMachine/label.c
    generateStateMachine/completion.c
    generateStateMachine/sources.c
    generateStateMachine/variable.c
    generateStateMachine/generator.c
    generateStateMachine/diff.c
    generateStateMachine/conversion.c
)

target_include_directories(corstate_generator PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine)
target_link_libraries(corstate_generator PUBLIC corstate_static)

add_executable(generateStateMachine generateStateMachine/main.c)
target_link_libraries(generateStateMachine PRIVATE corstate_generator)

target_compile_definitions(generateStateMachine PRIVATE
    CS_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    CS_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    CS_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

install(TARGETS generateStateMachine
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
