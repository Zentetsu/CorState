# File: checkBlink.cmake
# Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
# Author: Zentetsu
#
# ----
#
# Last Modified: Wed Dec 23 2026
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

# examples/blink, built and run as its README says, but without its pauses. The C version is built against an installed copy
# of the library. The traces of both versions must be the one expected, times apart.
#
#   cmake -DSOURCE= -DBUILD= -DWORK= -DC_COMPILER= -DC_FLAGS= [-DCXX_COMPILER=] [-DTOOL=] [-DPYTHON=] -P checkBlink.cmake

set(EXPECTED_STEPS [=[
{"t": *, "events": [{"start": true}, {"transition": 0}, {"enter": 1}]}
{"t": *, "events": [{"transition": 2}, {"enter": 1}], "count": 2, "last": *, "shortest": *, "longest": *}
{"t": *, "events": [{"transition": 1}, {"enter": 2}]}
{"t": *, "events": [{"transition": 4}, {"enter": 2}], "count": 99, "last": *, "shortest": *, "longest": *}
{"t": *, "events": [{"transition": 3}, {"enter": 3}]}
{"t": *, "events": [{"transition": 5}, {"end": true}]}
]=])

# Run a command in a folder, stop when it fails, and give what it prints.
function(run folder output)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY ${folder} RESULT_VARIABLE result OUTPUT_VARIABLE printed ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${ARGN}\nended with ${result}:\n${printed}${errors}")
    endif()
    set(${output} "${printed}" PARENT_SCOPE)
endfunction()

# Check what a version printed and saved, and give its trace with marks in the place of the date and of the times.
function(check version printed trace)
    if(NOT printed STREQUAL "off after 100 blinks\n")
        message(FATAL_ERROR "the ${version} version printed: ${printed}")
    endif()
    file(READ ${WORK}/${version}/blink.trace.jsonl text)
    string(REGEX REPLACE "\"date\": \"[^\"]*\"" "\"date\": \"*\"" text "${text}")
    string(REGEX REPLACE "\"(t|last|shortest|longest)\": [0-9]+" "\"\\1\": *" text "${text}")
    string(FIND "${text}" "\n" end)
    math(EXPR end "${end} + 1")
    string(SUBSTRING "${text}" ${end} -1 steps)
    if(NOT steps STREQUAL EXPECTED_STEPS)
        message(FATAL_ERROR "the trace of the ${version} version is:\n${steps}\ninstead of:\n${EXPECTED_STEPS}")
    endif()
    set(${trace} "${text}" PARENT_SCOPE)
endfunction()

# The example is copied, so that nothing is written beside its sources
file(REMOVE_RECURSE ${WORK})
file(COPY ${SOURCE}/examples/blink/c ${SOURCE}/examples/blink/python DESTINATION ${WORK} PATTERN build EXCLUDE PATTERN __pycache__ EXCLUDE)
file(REMOVE ${WORK}/c/blink.trace.jsonl ${WORK}/python/blink.trace.jsonl)

run(${WORK} printed ${CMAKE_COMMAND} --install ${BUILD} --prefix ${WORK}/installed)
run(${WORK}/c printed ${CMAKE_COMMAND} -S . -B build -DCMAKE_PREFIX_PATH=${WORK}/installed -DCMAKE_C_COMPILER=${C_COMPILER}
    "-DCMAKE_C_FLAGS=${C_FLAGS} -Wall -Wextra -Werror -include ${SOURCE}/project/tests/examples/noPause.h")
run(${WORK}/c printed ${CMAKE_COMMAND} --build build)
run(${WORK}/c printed ./build/blink)
check(c "${printed}" traceOfC)

if(CXX_COMPILER)
    run(${WORK}/c printed ${CXX_COMPILER} -x c++ -Wall -Wextra -Werror -fsyntax-only -I${WORK}/installed/include main.c blink.c)
endif()

if(TOOL)
    run(${WORK}/c printed ${TOOL} --check blink.json)
endif()

if(PYTHON)
    set(ENV{PYTHONPATH} ${SOURCE}/python)
    set(ENV{PYTHONDONTWRITEBYTECODE} 1)
    run(${WORK}/python printed ${PYTHON} -m CorState.generate --check blink.json)
    run(${WORK}/python printed ${PYTHON} -c "import runpy, time\ntime.sleep = lambda duration: None\nrunpy.run_path('run.py')")
    check(python "${printed}" traceOfPython)
    if(NOT traceOfC STREQUAL traceOfPython)
        message(FATAL_ERROR "the traces differ:\n${traceOfC}\n${traceOfPython}")
    endif()
else()
    message("no Python 3.9 or later: only the C version is checked")
endif()
