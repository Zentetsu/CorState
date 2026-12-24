# File: checkBlink.cmake
# Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
# Author: Zentetsu
#
# ----
#
# Last Modified: Thu Dec 24 2026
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

# examples/blink, built and run as its README says, but with pauses ten times shorter. The C version is built against an installed copy
# of the library. The traces of both versions must be the one expected, times apart. The live programs must have saved it
# during their run too: every file that they saved is kept, and checked.
#
#   cmake -DSOURCE= -DBUILD= -DWORK= -DC_COMPILER= -DC_FLAGS= [-DCXX_COMPILER=] [-DTOOL=] [-DPYTHON=] -P checkBlink.cmake

# Give the lines of the steps, for a number of blinks after the first one.
function(expect repeated steps)
    set(${steps} "{\"t\": *, \"events\": [{\"start\": true}, {\"transition\": 0}, {\"enter\": 1}]}
{\"t\": *, \"events\": [{\"transition\": 2}, {\"enter\": 1}], \"count\": 2, \"last\": *, \"shortest\": *, \"longest\": *}
{\"t\": *, \"events\": [{\"transition\": 1}, {\"enter\": 2}]}
{\"t\": *, \"events\": [{\"transition\": 4}, {\"enter\": 2}], \"count\": ${repeated}, \"last\": *, \"shortest\": *, \"longest\": *}
{\"t\": *, \"events\": [{\"transition\": 3}, {\"enter\": 3}]}
{\"t\": *, \"events\": [{\"transition\": 5}, {\"end\": true}]}
" PARENT_SCOPE)
endfunction()

# What the Python programs run with: the pauses are shorter, and each file saved is kept, as exampleHooks.h does in C.
set(PYTHON_HOOKS [=[
import itertools, runpy, shutil, sys, time
from CorState import StateMachine
sleep, saveTrace, numbers = time.sleep, StateMachine.saveTrace, itertools.count()
time.sleep = lambda duration: sleep(duration / 10)
def saveAndKeep(machine, path):
    saveTrace(machine, path)
    shutil.copyfile(path, "saved.%d.jsonl" % next(numbers))
StateMachine.saveTrace = saveAndKeep
sys.path.insert(0, ".")
runpy.run_path(sys.argv[1])
]=])

# Run a command in a folder, stop when it fails, and give what it prints.
function(run folder output)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY ${folder} RESULT_VARIABLE result OUTPUT_VARIABLE printed ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${ARGN}\nended with ${result}:\n${printed}${errors}")
    endif()
    set(${output} "${printed}" PARENT_SCOPE)
endfunction()

# Read a trace, with marks in the place of the date and of the times, and separate its first line from its steps.
function(readTrace path first steps)
    file(READ ${path} text)
    string(REGEX REPLACE "\"date\": \"[^\"]*\"" "\"date\": \"*\"" text "${text}")
    string(REGEX REPLACE "\"(t|last|shortest|longest)\": [0-9]+" "\"\\1\": *" text "${text}")
    string(FIND "${text}" "\n" end)
    math(EXPR end "${end} + 1")
    string(SUBSTRING "${text}" 0 ${end} line)
    string(SUBSTRING "${text}" ${end} -1 others)
    set(${first} "${line}" PARENT_SCOPE)
    set(${steps} "${others}" PARENT_SCOPE)
endfunction()

# Check what a program printed and saved, and give the first line of its trace.
function(check folder printed wantedPrint repeated trace)
    if(NOT printed MATCHES "^${wantedPrint}$")
        message(FATAL_ERROR "in ${folder}, the program printed: ${printed}")
    endif()
    expect(${repeated} wanted)
    readTrace(${folder}/blink.trace.jsonl first steps)
    if(NOT steps STREQUAL wanted)
        message(FATAL_ERROR "in ${folder}, the trace is:\n${steps}\ninstead of:\n${wanted}")
    endif()
    set(${trace} "${first}" PARENT_SCOPE)
endfunction()

# Check every file that a live program saved: complete lines, the same machine, the beginning of the run, and each time as many steps
# at least. The count of a line that is not over yet is any number. One of them at least was saved when the light was blinking.
function(checkSaves folder count)
    expect(* wanted)
    string(REGEX REPLACE ", \"count\": [^}]*}" "}" wanted "${wanted}")
    readTrace(${folder}/blink.trace.jsonl wantedFirst steps)
    set(before 0)
    set(blinkingCount 0)
    math(EXPR last "${count} - 1")

    foreach(number RANGE ${last})
        readTrace(${folder}/saved.${number}.jsonl first steps)
        string(REGEX MATCHALL "\"count\": [0-9]+" repeats "${steps}")
        string(REGEX MATCHALL "\n" lines "${steps}")
        list(LENGTH lines total)
        foreach(repeat IN LISTS repeats)
            string(REGEX REPLACE "[^0-9]" "" repeat "${repeat}")
            math(EXPR total "${total} + ${repeat} - 1")
        endforeach()
        string(REGEX REPLACE ", \"count\": [0-9]+, \"last\": \\*, \"shortest\": \\*, \"longest\": \\*}" "}" steps "${steps}")
        string(FIND "${wanted}" "${steps}" place)
        if(NOT first STREQUAL wantedFirst OR NOT place EQUAL 0 OR total LESS before)
            file(READ ${folder}/saved.${number}.jsonl text)
            message(FATAL_ERROR "in ${folder}, the save ${number}, after one of ${before} steps, is wrong:\n${text}")
        endif()
        if(total GREATER 4 AND total LESS 503)
            math(EXPR blinkingCount "${blinkingCount} + 1")
        endif()
        set(before ${total})
    endforeach()

    if(blinkingCount EQUAL 0)
        message(FATAL_ERROR "in ${folder}, no save was made while the light was blinking")
    endif()
    message("${folder}: ${count} saves, ${blinkingCount} while the light was blinking")
endfunction()

# Check a live program: what it printed, its last trace, and all those that it saved during the run.
function(checkLive folder printed trace)
    check(${folder} "${printed}" "off after 500 blinks\nsaved [0-9]+ times during the run\n" 499 first)
    string(REGEX REPLACE ".*saved ([0-9]+) times.*" "\\1" count "${printed}")
    if(count EQUAL 0)
        message(FATAL_ERROR "in ${folder}, nothing was saved during the run")
    endif()
    checkSaves(${folder} ${count})
    set(${trace} "${first}" PARENT_SCOPE)
endfunction()

# The example is copied, so that nothing is written beside its sources
file(REMOVE_RECURSE ${WORK})
file(COPY ${SOURCE}/examples/blink/c ${SOURCE}/examples/blink/python DESTINATION ${WORK}
    PATTERN build EXCLUDE PATTERN __pycache__ EXCLUDE PATTERN *.jsonl EXCLUDE)

run(${WORK} printed ${CMAKE_COMMAND} --install ${BUILD} --prefix ${WORK}/installed)
run(${WORK}/c printed ${CMAKE_COMMAND} -S . -B build -DCMAKE_PREFIX_PATH=${WORK}/installed -DCMAKE_C_COMPILER=${C_COMPILER}
    "-DCMAKE_C_FLAGS=${C_FLAGS} -Wall -Wextra -Werror -I${WORK}/installed/include -include ${SOURCE}/project/tests/examples/exampleHooks.h")
run(${WORK}/c printed ${CMAKE_COMMAND} --build build)
run(${WORK}/c printed ./build/blink)
check(${WORK}/c "${printed}" "off after 100 blinks\n" 99 traceOfC)
run(${WORK}/c printed ./build/blinkLive)
checkLive(${WORK}/c "${printed}" liveTrace)
if(NOT traceOfC STREQUAL liveTrace)
    message(FATAL_ERROR "the live program describes another machine:\n${liveTrace}")
endif()

if(CXX_COMPILER)
    foreach(program IN ITEMS main mainLive)
        run(${WORK}/c printed ${CXX_COMPILER} -x c++ -Wall -Wextra -Werror -fsyntax-only -I${WORK}/installed/include ${program}.c blink.c)
    endforeach()
endif()

if(TOOL)
    run(${WORK}/c printed ${TOOL} --check blink.json)
endif()

if(PYTHON)
    set(ENV{PYTHONPATH} ${SOURCE}/python)
    set(ENV{PYTHONDONTWRITEBYTECODE} 1)
    run(${WORK}/python printed ${PYTHON} -m CorState.generate --check blink.json)
    run(${WORK}/python printed ${PYTHON} -c "${PYTHON_HOOKS}" run.py)
    check(${WORK}/python "${printed}" "off after 100 blinks\n" 99 traceOfPython)
    if(NOT traceOfC STREQUAL traceOfPython)
        message(FATAL_ERROR "the machines differ:\n${traceOfC}\n${traceOfPython}")
    endif()
    run(${WORK}/python printed ${PYTHON} -c "${PYTHON_HOOKS}" runLive.py)
    checkLive(${WORK}/python "${printed}" liveTrace)
else()
    message("no Python 3.9 or later: only the C version is checked")
endif()
