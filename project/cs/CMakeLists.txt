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
include(CMakePackageConfigHelpers)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

# -----------------------------------------------------------------------------
# Sources — one block per module (docs/ARCHITECTURE.md)
# -----------------------------------------------------------------------------
set(CS_SOURCES
    # container
    ${SRC_DIR}/container/data_type.c
    ${SRC_DIR}/container/generic_list.c
    ${SRC_DIR}/container/dictionary.c
    # machine
    ${SRC_DIR}/machine/state.c
    ${SRC_DIR}/machine/transition.c
    ${SRC_DIR}/machine/state_machine.c
    # trace — T1 to T12
    ${SRC_DIR}/trace/recorder.c
    ${SRC_DIR}/trace/trace.c
    # report — D1, B17
    ${SRC_DIR}/report/report.c
    # integrity — B14, D3, File format
    ${SRC_DIR}/integrity/parents.c
    ${SRC_DIR}/integrity/integrity.c
    # loader — B13, B20
    ${SRC_DIR}/loader/lookup.c
    ${SRC_DIR}/loader/content.c
    ${SRC_DIR}/loader/loader.c
    # engine — B1 to B12, B15, B16
    ${SRC_DIR}/engine/engine.c
    # vendored
    ${SRC_DIR}/vendor/cjson/cJSON.c
)

# ENABLE_LOCALES: cJSON reads 1.0 also in a program that chose a language where it is written 1,0
set_source_files_properties(${SRC_DIR}/vendor/cjson/cJSON.c PROPERTIES
    COMPILE_FLAGS "-w"
    COMPILE_DEFINITIONS ENABLE_LOCALES
)

# Files can be loaded by several threads (B19): a lock protects cJSON
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# -----------------------------------------------------------------------------
# Every source is compiled once ...
# -----------------------------------------------------------------------------
add_library(corstate_objects OBJECT ${CS_SOURCES})

set_target_properties(corstate_objects PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden            # only functions marked CS_API are exported
)

target_include_directories(corstate_objects PRIVATE
    ${INCLUDE_DIR}
    ${SRC_DIR}
)

# -----------------------------------------------------------------------------
# ... and packaged twice
#
# -rdynamic is passed on to the programs that link the library: the loader finds
# their actions and evaluations by name only if the program exports them.
# -----------------------------------------------------------------------------
# The shared library programs link: public headers only.
add_library(CorState SHARED $<TARGET_OBJECTS:corstate_objects>)

set_target_properties(CorState PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

target_include_directories(CorState PUBLIC
    $<BUILD_INTERFACE:${INCLUDE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(CorState PRIVATE ${CMAKE_DL_LIBS} Threads::Threads)
target_link_options(CorState INTERFACE -rdynamic)

# A static library for the tests and the tools: internal headers reachable. Not installed.
add_library(corstate_static STATIC $<TARGET_OBJECTS:corstate_objects>)

target_include_directories(corstate_static PUBLIC
    ${INCLUDE_DIR}
    ${SRC_DIR}
)
target_link_libraries(corstate_static PUBLIC ${CMAKE_DL_LIBS} Threads::Threads)
target_link_options(corstate_static INTERFACE -rdynamic)

# -----------------------------------------------------------------------------
# CMake package config
# -----------------------------------------------------------------------------
configure_package_config_file(
    ${CMAKE_SOURCE_DIR}/cmake/CorStateConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/CorStateConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CorState
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/CorStateConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/CorStateConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/CorStateConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CorState
)

# -----------------------------------------------------------------------------
# Install rules
# -----------------------------------------------------------------------------
install(TARGETS CorState
    EXPORT CorStateTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Public headers: corstate.h, types.h and error.h only
install(DIRECTORY ${INCLUDE_DIR}/corstate
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# CMake export targets — allows find_package(CorState)
install(EXPORT CorStateTargets
    FILE CorStateTargets.cmake
    NAMESPACE CorState::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/CorState
)
