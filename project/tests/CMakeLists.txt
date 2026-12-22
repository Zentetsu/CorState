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

# -----------------------------------------------------------------------------
# One test program per module: project/tests/<module>/test_<module>.c
#
# Each links the static library, so it can call the module's internal functions.
# A Unity program's exit code is its number of failed tests; CTest uses it as is.
#
# Test data lives in project/tests/data/: the machines, and the functions they name.
# Tests reach the machines through CS_TEST_DATA_DIR, e.g. CS_TEST_DATA_DIR "/test_1.json".
#
# A module whose test file does not exist yet is reported at configure time.
# -----------------------------------------------------------------------------
set(CS_TEST_MODULES
    dataType
    genericList
    dictionary
    state
    transition
    stateMachine
    report
    parents
    integrity
    lookup
    loader
    engine
    api
)

set(CS_TESTS_MISSING "")

foreach(module IN LISTS CS_TEST_MODULES)
    set(source ${CMAKE_CURRENT_SOURCE_DIR}/${module}/test_${module}.c)
    if(NOT EXISTS ${source})
        list(APPEND CS_TESTS_MISSING test_${module})
        continue()
    endif()

    add_executable(test_${module} ${source})
    target_link_libraries(test_${module} PRIVATE corstate_static unity)
    target_compile_definitions(test_${module} PRIVATE CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME test_${module} COMMAND test_${module})
    set_tests_properties(test_${module} PROPERTIES TIMEOUT 30)
endforeach()

# The functions named by test_1.json and test_2.json
target_sources(test_api PRIVATE data/test_1.c data/test_2.c)

if(CS_TESTS_MISSING)
    list(LENGTH CS_TESTS_MISSING missing_count)
    message(STATUS "Tests not written yet (${missing_count}): ${CS_TESTS_MISSING}")
endif()

# -----------------------------------------------------------------------------
# The public API exactly as programs see it
#
# These link the SHARED library: only include/ is visible, and only exported
# functions can be called — unlike the tests above, which link the static one.
# -----------------------------------------------------------------------------
add_test(NAME api_exported_symbols
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:CorState> -DSYSTEM=${CMAKE_SYSTEM_NAME}
            -P ${CMAKE_SOURCE_DIR}/cmake/checkExportedSymbols.cmake)

add_executable(test_public_header_c api/publicHeader.c)
target_link_libraries(test_public_header_c PRIVATE CorState)
add_test(NAME test_public_header_c COMMAND test_public_header_c)
set_tests_properties(test_public_header_c PROPERTIES TIMEOUT 30)

if(CMAKE_CXX_COMPILER)
    add_executable(test_public_header_cpp api/publicHeader.cpp)
    set_target_properties(test_public_header_cpp PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_link_libraries(test_public_header_cpp PRIVATE CorState)
    add_test(NAME test_public_header_cpp COMMAND test_public_header_cpp)
    set_tests_properties(test_public_header_cpp PROPERTIES TIMEOUT 30)
else()
    message(STATUS "No C++ compiler: test_public_header_cpp skipped")
endif()
