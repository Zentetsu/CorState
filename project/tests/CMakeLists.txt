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
# Tests reach the machines through CS_TEST_DATA_DIR, e.g. CS_TEST_DATA_DIR "/test_1.json",
# and write their own files in CS_TEST_OUTPUT_DIR. support/ holds what several tests share.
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

find_package(Threads REQUIRED)

foreach(module IN LISTS CS_TEST_MODULES)
    set(source ${CMAKE_CURRENT_SOURCE_DIR}/${module}/test_${module}.c)
    add_executable(test_${module} ${source} support/support.c)
    target_include_directories(test_${module} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_${module} PRIVATE corstate_static unity Threads::Threads)
    target_compile_definitions(test_${module} PRIVATE
        CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
        CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
    )
    add_test(NAME test_${module} COMMAND test_${module})
    set_tests_properties(test_${module} PROPERTIES TIMEOUT 30)
endforeach()

# The functions named by test_1.json and test_2.json
target_sources(test_api PRIVATE data/test_1.c data/test_2.c)

# -----------------------------------------------------------------------------
# Memory (B18)
#
# The library is compiled a second time with its memory functions and fopen
# replaced by those of test_memory.c, which count the calls and can refuse them.
# -----------------------------------------------------------------------------
get_target_property(CS_LIBRARY_SOURCES corstate_objects SOURCES)
add_library(corstate_counted STATIC ${CS_LIBRARY_SOURCES})
target_include_directories(corstate_counted PUBLIC $<TARGET_PROPERTY:corstate_static,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(corstate_counted PUBLIC ${CMAKE_DL_LIBS})
target_link_options(corstate_counted INTERFACE -rdynamic)
target_compile_definitions(corstate_counted PRIVATE
    malloc=testMalloc
    calloc=testCalloc
    realloc=testRealloc
    free=testFree
    fopen=testFopen
)

add_executable(test_memory memory/test_memory.c support/support.c)
target_include_directories(test_memory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_memory PRIVATE corstate_counted unity)
target_compile_definitions(test_memory PRIVATE CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME test_memory COMMAND test_memory)
set_tests_properties(test_memory PROPERTIES TIMEOUT 30)

# -----------------------------------------------------------------------------
# The public API exactly as programs see it
#
# These link the SHARED library: only include/ is visible, and only exported
# functions can be called — unlike the tests above, which link the static one.
# -----------------------------------------------------------------------------
add_test(NAME api_exported_symbols
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:CorState> -DSYSTEM=${CMAKE_SYSTEM_NAME}
            -P ${CMAKE_SOURCE_DIR}/cmake/checkExportedSymbols.cmake)

# C and C++ are both supported: the same programs exist in each. usage/scenarios.h
# is compiled by both. `ctest -L "^C$"` and `ctest -L "^CXX$"` run them apart.
set(CS_LANGUAGE_PROGRAMS test_public_header_c test_usage_c)
add_executable(test_public_header_c api/publicHeader.c)
add_executable(test_usage_c usage/test_usage_c.c usage/robotMachine.c)
set_target_properties(test_public_header_c test_usage_c PROPERTIES LABELS C)
target_compile_options(test_public_header_c PRIVATE -Werror -Wstrict-prototypes -Wconversion)

if(CMAKE_CXX_COMPILER)
    list(APPEND CS_LANGUAGE_PROGRAMS test_public_header_cpp test_usage_cpp)
    add_executable(test_public_header_cpp api/publicHeader.cpp)
    add_executable(test_usage_cpp usage/test_usage_cpp.cpp usage/robotMachine.cpp)
    set_target_properties(test_public_header_cpp test_usage_cpp PROPERTIES
        LABELS CXX
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    target_compile_options(test_public_header_cpp PRIVATE
        -Werror -Wconversion -Wold-style-cast -Wzero-as-null-pointer-constant)
endif()

foreach(program IN LISTS CS_LANGUAGE_PROGRAMS)
    get_target_property(language ${program} LABELS)
    target_link_libraries(${program} PRIVATE CorState)
    add_test(NAME ${program} COMMAND ${program})
    set_tests_properties(${program} PROPERTIES TIMEOUT 30 LABELS ${language})

    if(program MATCHES "usage")
        target_link_libraries(${program} PRIVATE unity)
        target_include_directories(${program} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        target_compile_options(${program} PRIVATE -Werror)
        target_compile_definitions(${program} PRIVATE CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    endif()
endforeach()
