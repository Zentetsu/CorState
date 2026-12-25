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
    recorder
    trace
    report
    parents
    integrity
    lookup
    loader
    engine
    machines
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

# Functions of the user in a library of theirs. The program calls none of them, so the
# linker is told to keep the library: each system has its own option for that.
add_library(user_library SHARED lookup/userLibrary.c)
target_include_directories(user_library PRIVATE ${CMAKE_SOURCE_DIR}/project/cs/include)
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_link_options(test_lookup PRIVATE -Wl,-needed_library,$<TARGET_FILE:user_library>)
else()
    target_link_options(test_lookup PRIVATE -Wl,--no-as-needed)
endif()
target_link_libraries(test_lookup PRIVATE user_library)

# The same tests in a program that is not position independent. Not on macOS: there is no such program on arm64, where
# the linker makes every program position independent.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    add_executable(test_lookup_fixed lookup/test_lookup.c support/support.c)
    target_include_directories(test_lookup_fixed PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_lookup_fixed PRIVATE CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_options(test_lookup_fixed PRIVATE -fno-pie)
    target_link_options(test_lookup_fixed PRIVATE -no-pie -Wl,--no-as-needed)
    target_link_libraries(test_lookup_fixed PRIVATE corstate_static unity user_library)
    add_test(NAME test_lookup_fixed COMMAND test_lookup_fixed)
    set_tests_properties(test_lookup_fixed PROPERTIES TIMEOUT 30)
endif()

# The functions named by test_1.json and test_2.json
target_sources(test_api PRIVATE data/test_1.c data/test_2.c)

# -----------------------------------------------------------------------------
# Without memory, and nothing lost
#
# The library is compiled a second time with its memory functions replaced by those
# of test_memory.c, which count the calls and can refuse them.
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
)

add_executable(test_memory memory/test_memory.c)
target_include_directories(test_memory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_memory PRIVATE corstate_counted unity)
target_compile_definitions(test_memory PRIVATE
    CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
)
add_test(NAME test_memory COMMAND test_memory)
set_tests_properties(test_memory PROPERTIES TIMEOUT 30)

# -----------------------------------------------------------------------------
# A step uses nothing (B18)
#
# step/stepTrap.c takes the place of malloc in the whole process, and forbids every
# system call. The sanitizers do both for themselves, so this program is compiled
# without them, with its own copy of the library. Linux with glibc only.
# -----------------------------------------------------------------------------
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    get_target_property(CS_LIBRARY_SOURCES corstate_objects SOURCES)
    get_target_property(CS_UNITY_DIR unity SOURCE_DIR)
    add_executable(test_step step/test_step.c step/stepTrap.c ${CS_UNITY_DIR}/src/unity.c ${CS_LIBRARY_SOURCES})
    target_include_directories(test_step PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/project/cs/include
        ${CMAKE_SOURCE_DIR}/project/cs/src
        ${CS_UNITY_DIR}/src
    )
    target_compile_definitions(test_step PRIVATE CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    target_link_libraries(test_step PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
    target_compile_options(test_step PRIVATE -fno-sanitize=all)
    target_link_options(test_step PRIVATE -rdynamic -fno-sanitize=all)
    add_test(NAME test_step COMMAND test_step)
    set_tests_properties(test_step PROPERTIES TIMEOUT 60)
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
        target_compile_definitions(${program} PRIVATE
            CS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
            CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        )
    endif()
endforeach()

# CS_ACTION and CS_EVALUATION in each version of each language, declared in a header and
# defined in a source, with the warnings that a program may ask for.
set(CS_MACRO_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wmissing-declarations -Werror)
foreach(standard IN ITEMS c11 c17 c2x)
    add_library(macros_${standard} OBJECT usage/robotMachine.c)
    target_compile_options(macros_${standard} PRIVATE
        -std=${standard} ${CS_MACRO_WARNINGS} -Wstrict-prototypes -Wmissing-prototypes)
    target_include_directories(macros_${standard} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/project/cs/include)
endforeach()

if(CMAKE_CXX_COMPILER)
    foreach(standard IN ITEMS 11 14 17 20 23)
        add_library(macros_cpp${standard} OBJECT usage/robotMachine.cpp)
        target_compile_options(macros_cpp${standard} PRIVATE
            -std=c++${standard} ${CS_MACRO_WARNINGS} -Wold-style-cast -Wzero-as-null-pointer-constant)
        target_include_directories(macros_cpp${standard} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/project/cs/include)
    endforeach()
endif()

# -----------------------------------------------------------------------------
# examples/blink, in C and in Python: built with an installed copy of the library, and run
# -----------------------------------------------------------------------------
find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
set(CS_EXAMPLE_FLAGS "")
set(CS_EXAMPLE_TOOL "")
if(BUILD_TOOLS)
    set(CS_EXAMPLE_TOOL $<TARGET_FILE:generateStateMachine>)
endif()
if(SANITIZE_THREAD)
    set(CS_EXAMPLE_FLAGS "-fsanitize=thread")
elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CS_EXAMPLE_FLAGS "-fsanitize=address,undefined")
endif()
if(NOT Python3_Interpreter_FOUND)
    message(STATUS "Python 3.9 or later was not found: the Python version of examples/blink is not tested")
endif()
add_test(NAME example_blink COMMAND ${CMAKE_COMMAND}
    -DSOURCE=${PROJECT_SOURCE_DIR}
    -DBUILD=${PROJECT_BINARY_DIR}
    -DWORK=${CMAKE_CURRENT_BINARY_DIR}/example_blink
    -DC_COMPILER=${CMAKE_C_COMPILER}
    -DC_FLAGS=${CS_EXAMPLE_FLAGS}
    -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
    -DTOOL=${CS_EXAMPLE_TOOL}
    -DPYTHON=${Python3_EXECUTABLE}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/examples/checkBlink.cmake)
set_tests_properties(example_blink PROPERTIES TIMEOUT 60)

# -----------------------------------------------------------------------------
# generateStateMachine (B20)
# -----------------------------------------------------------------------------
if(BUILD_TOOLS)
    add_executable(test_scanner generateStateMachine/test_scanner.c)
    target_link_libraries(test_scanner PRIVATE corstate_generator unity)
    add_test(NAME test_scanner COMMAND test_scanner)
    set_tests_properties(test_scanner PROPERTIES TIMEOUT 30)

    # These run the command itself
    add_executable(test_generateStateMachine
        generateStateMachine/test_generateStateMachine.c
        generateStateMachine/toolRunner.c
    )
    add_dependencies(test_generateStateMachine generateStateMachine)
    target_include_directories(test_generateStateMachine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_generateStateMachine PRIVATE unity)
    target_compile_definitions(test_generateStateMachine PRIVATE
        CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
    )
    add_test(NAME test_generateStateMachine COMMAND test_generateStateMachine)
    set_tests_properties(test_generateStateMachine PROPERTIES TIMEOUT 60)

    # From a machine and an empty folder to a program that loads the machine. The
    # files are created during the build, and compiled with every warning as an error.
    set(CS_GENERATED_LANGUAGES c)
    if(CMAKE_CXX_COMPILER)
        list(APPEND CS_GENERATED_LANGUAGES cpp)
    endif()

    foreach(language IN LISTS CS_GENERATED_LANGUAGES)
        set(machine ${CMAKE_CURRENT_SOURCE_DIR}/data/generated_${language}.json)
        set(folder ${CMAKE_CURRENT_BINARY_DIR}/generated_${language})
        add_custom_command(
            OUTPUT ${folder}/robot.${language}
            COMMAND ${CMAKE_COMMAND} -E remove_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E chdir ${folder} $<TARGET_FILE:generateStateMachine> ${machine}
            DEPENDS generateStateMachine ${machine}
            COMMENT "Creating the functions of generated_${language}.json"
        )
        set_source_files_properties(${folder}/robot.${language} PROPERTIES
            COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic;-Werror")

        add_executable(test_generated_${language} generateStateMachine/loadGenerated.c ${folder}/robot.${language})
        set_target_properties(test_generated_${language} PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED ON
            CXX_EXTENSIONS OFF
        )
        target_link_libraries(test_generated_${language} PRIVATE CorState)
        target_compile_definitions(test_generated_${language} PRIVATE CS_TEST_MACHINE="${machine}")
        add_test(NAME test_generated_${language} COMMAND test_generated_${language})
        set_tests_properties(test_generated_${language} PROPERTIES TIMEOUT 30)

        set(header h)
        if(language STREQUAL "cpp")
            set(header hpp)
        endif()

        # Each row of the table of variables, compiled with the same warnings and read back
        set(machine ${CMAKE_CURRENT_SOURCE_DIR}/data/variables_${language}.json)
        set(folder ${CMAKE_CURRENT_BINARY_DIR}/variables_${language})
        add_custom_command(
            OUTPUT ${folder}/variables.${language}
            COMMAND ${CMAKE_COMMAND} -E remove_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E chdir ${folder} $<TARGET_FILE:generateStateMachine> ${machine}
            DEPENDS generateStateMachine ${machine}
            COMMENT "Creating the variables of variables_${language}.json"
        )
        add_executable(test_variables_${language} generateStateMachine/checkVariables.${language} ${folder}/variables.${language})
        set_target_properties(test_variables_${language} PROPERTIES C_STANDARD 11 C_EXTENSIONS OFF CXX_STANDARD 11 CXX_EXTENSIONS OFF)
        target_compile_options(test_variables_${language} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wmissing-declarations -Werror)
        set_source_files_properties(generateStateMachine/checkVariables.${language} PROPERTIES
            COMPILE_OPTIONS "-include;${folder}/variables.${header}"
            OBJECT_DEPENDS ${folder}/variables.${language})
        target_link_libraries(test_variables_${language} PRIVATE CorState)
        add_test(NAME test_variables_${language} COMMAND test_variables_${language})
        set_tests_properties(test_variables_${language} PROPERTIES TIMEOUT 30)

        # The functions of answers/old.* rewritten with the macros: the same strict compilation,
        # then --check and csLoadJSONFile, which both refuse them before (answer_old)
        set(answers ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers)
        set(folder ${CMAKE_CURRENT_BINARY_DIR}/converted_${language})
        add_custom_command(
            OUTPUT ${folder}/old.${language}
            COMMAND ${CMAKE_COMMAND} -E remove_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${folder}
            COMMAND ${CMAKE_COMMAND} -E copy ${answers}/old.${header} ${answers}/old.${language} ${folder}
            COMMAND ${CMAKE_COMMAND} -E copy ${answers}/old_${language}.json ${folder}/right_${language}.json
            COMMAND ${CMAKE_COMMAND} -E chdir ${folder} $<TARGET_FILE:generateStateMachine> --convert right_${language}.json
            DEPENDS generateStateMachine ${answers}/old.${header} ${answers}/old.${language} ${answers}/old_${language}.json
            COMMENT "Converting the functions of old_${language}.json"
        )
        set_source_files_properties(${folder}/old.${language} PROPERTIES
            COMPILE_OPTIONS "-Wall;-Wextra;-Wpedantic;-Wshadow;-Wconversion;-Wmissing-declarations;-Werror")
        add_executable(test_converted_${language} generateStateMachine/checkAnswer.c ${folder}/old.${language})
        add_dependencies(test_converted_${language} generateStateMachine)
        target_link_libraries(test_converted_${language} PRIVATE CorState)
        target_compile_definitions(test_converted_${language} PRIVATE
            CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
            CS_TEST_MACHINE="${folder}/right_${language}.json"
        )
        add_test(NAME test_converted_${language} COMMAND test_converted_${language} WORKING_DIRECTORY ${folder})
        set_tests_properties(test_converted_${language} PROPERTIES TIMEOUT 30)
    endforeach()

    # The text of a variable is written so that the compiled program has the same bytes
    if(CMAKE_CXX_COMPILER)
        add_executable(test_generated_text generateStateMachine/checkText.cpp ${CMAKE_CURRENT_BINARY_DIR}/generated_cpp/robot.cpp)
        add_dependencies(test_generated_text test_generated_cpp)
        set_target_properties(test_generated_text PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        target_link_libraries(test_generated_text PRIVATE CorState)
        target_compile_options(test_generated_text PRIVATE -trigraphs)
        add_test(NAME test_generated_text COMMAND test_generated_text)
        set_tests_properties(test_generated_text PROPERTIES TIMEOUT 30)
    endif()

    # Two sources that define the same action cannot be linked: the symbol of the macro is the same in both
    add_test(NAME test_duplicate_action COMMAND ${CMAKE_C_COMPILER} -shared -fPIC
        -I${PROJECT_SOURCE_DIR}/project/cs/include
        ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers/right.c
        ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers/right.c
        -o ${CMAKE_CURRENT_BINARY_DIR}/duplicate_action
    )
    set_tests_properties(test_duplicate_action PROPERTIES
        PASS_REGULAR_EXPRESSION "(multiple definition of|duplicate symbol).*csAction_answerAction")

    add_executable(test_conversion
        generateStateMachine/test_conversion.c
        generateStateMachine/toolRunner.c
    )
    add_dependencies(test_conversion generateStateMachine)
    target_include_directories(test_conversion PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_conversion PRIVATE unity)
    target_compile_definitions(test_conversion PRIVATE
        CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
    )
    add_test(NAME test_conversion COMMAND test_conversion)
    set_tests_properties(test_conversion PROPERTIES TIMEOUT 60)

    add_executable(test_sources
        generateStateMachine/test_sources.c
        generateStateMachine/toolRunner.c
    )
    add_dependencies(test_sources generateStateMachine)
    target_include_directories(test_sources PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_sources PRIVATE unity)
    target_compile_definitions(test_sources PRIVATE
        CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
    )
    add_test(NAME test_sources COMMAND test_sources)
    set_tests_properties(test_sources PROPERTIES TIMEOUT 60)

    add_executable(test_systems
        generateStateMachine/test_systems.c
        generateStateMachine/toolRunner.c
    )
    add_dependencies(test_systems generateStateMachine)
    target_include_directories(test_systems PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_systems PRIVATE unity)
    target_compile_definitions(test_systems PRIVATE
        CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}"
        CS_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
    )
    add_test(NAME test_systems COMMAND test_systems)
    set_tests_properties(test_systems PROPERTIES TIMEOUT 60)

    # The files are written with rename, which this program makes fail when it wants
    add_executable(test_textFile
        generateStateMachine/test_textFile.c
        ${CMAKE_SOURCE_DIR}/project/tools/generateStateMachine/textFile.c
        ${CMAKE_SOURCE_DIR}/project/tools/generateStateMachine/util.c
    )
    set_property(TARGET test_textFile PROPERTY COMPILE_DEFINITIONS rename=testRename CS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}")
    target_include_directories(test_textFile PRIVATE ${CMAKE_SOURCE_DIR}/project/tools/generateStateMachine)
    target_link_libraries(test_textFile PRIVATE unity)
    add_test(NAME test_textFile COMMAND test_textFile)
    set_tests_properties(test_textFile PROPERTIES TIMEOUT 30)

    # The answer of --check is the one of csLoadJSONFile: each file of answers/ holds
    # one function written in a way, compiled then loaded. Those of linux.* and macos.* have the
    # labels of one system: the other one refuses them.
    set(CS_ANSWERS_c right missing static inline undefined system other old linux macos)
    set(CS_ANSWERS_cpp right extern_c missing static inline undefined mangled system other old linux macos)

    foreach(language IN LISTS CS_GENERATED_LANGUAGES)
        foreach(answer IN LISTS CS_ANSWERS_${language})
            set(program answer_${answer}_${language})
            add_executable(${program} generateStateMachine/checkAnswer.c generateStateMachine/answers/${answer}.${language})
            add_dependencies(${program} generateStateMachine)
            target_link_libraries(${program} PRIVATE CorState)
            target_compile_options(${program} PRIVATE -Wno-unused-function)
            target_compile_definitions(${program} PRIVATE
                CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
                CS_TEST_MACHINE="${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers/${answer}_${language}.json"
            )
            add_test(NAME ${program}
                COMMAND ${program}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers
            )
            set_tests_properties(${program} PROPERTIES TIMEOUT 30)
        endforeach()

        # The same with functions in the files of the key "sources": three translation units, one of them in C
        foreach(answer IN ITEMS right absent)
            set(program answer_${answer}_listed_${language})
            set(camera camera)
            if(answer STREQUAL "absent")
                set(camera lessCamera)
            endif()
            add_executable(${program}
                generateStateMachine/checkAnswer.c
                generateStateMachine/answers/listed/robot.${language}
                generateStateMachine/answers/listed/${camera}.${language}
                generateStateMachine/answers/listed/wheels.c
            )
            add_dependencies(${program} generateStateMachine)
            target_link_libraries(${program} PRIVATE CorState)
            target_compile_options(${program} PRIVATE -Wall -Wextra -Wpedantic -Werror)
            target_compile_definitions(${program} PRIVATE
                CS_TOOL_PATH="$<TARGET_FILE:generateStateMachine>"
                CS_TEST_MACHINE="${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers/${answer}_listed_${language}.json"
            )
            add_test(NAME ${program}
                COMMAND ${program}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/generateStateMachine/answers
            )
            set_tests_properties(${program} PROPERTIES TIMEOUT 30)
        endforeach()
    endforeach()
else()
    message(STATUS "BUILD_TOOLS is OFF: the tests of generateStateMachine are skipped")
endif()
