# File: check_blink.cmake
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

# examples/blink, built and run as its README says, but with pauses ten times shorter. The C version is built against an installed copy
# of the library. The traces of both versions must be the one expected, times apart. The live programs must have saved it
# during their run too: every file that they saved is kept, and checked.
#
#   cmake -DSOURCE= -DBUILD= -DWORK= -DC_COMPILER= -DC_FLAGS= [-DCXX_COMPILER=] [-DTOOL=] [-DPYTHON=] -P check_blink.cmake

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

# What the Python programs run with: the pauses are shorter, and each file saved is kept, as example_hooks.h does in C.
set(PYTHON_HOOKS [=[
import itertools, runpy, shutil, sys, time
from corstate import StateMachine
sleep, save_trace, numbers = time.sleep, StateMachine.save_trace, itertools.count()
time.sleep = lambda duration: sleep(duration / 10)
def save_and_keep(machine, path):
    save_trace(machine, path)
    shutil.copyfile(path, "saved.%d.jsonl" % next(numbers))
StateMachine.save_trace = save_and_keep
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
function(read_trace path first steps)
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
function(check folder printed wanted_print repeated trace)
    if(NOT printed MATCHES "^${wanted_print}$")
        message(FATAL_ERROR "in ${folder}, the program printed: ${printed}")
    endif()
    expect(${repeated} wanted)
    read_trace(${folder}/blink.trace.jsonl first steps)
    if(NOT steps STREQUAL wanted)
        message(FATAL_ERROR "in ${folder}, the trace is:\n${steps}\ninstead of:\n${wanted}")
    endif()
    set(${trace} "${first}" PARENT_SCOPE)
endfunction()

# Check every file that a live program saved: complete lines, the same machine, the beginning of the run, and each time as many steps
# at least. The count of a line that is not over yet is any number. One of them at least was saved when the light was blinking.
function(check_saves folder count)
    expect(* wanted)
    string(REGEX REPLACE ", \"count\": [^}]*}" "}" wanted "${wanted}")
    read_trace(${folder}/blink.trace.jsonl wanted_first steps)
    set(before 0)
    set(blinking_count 0)
    math(EXPR last "${count} - 1")

    foreach(number RANGE ${last})
        read_trace(${folder}/saved.${number}.jsonl first steps)
        string(REGEX MATCHALL "\"count\": [0-9]+" repeats "${steps}")
        string(REGEX MATCHALL "\n" lines "${steps}")
        list(LENGTH lines total)
        foreach(repeat IN LISTS repeats)
            string(REGEX REPLACE "[^0-9]" "" repeat "${repeat}")
            math(EXPR total "${total} + ${repeat} - 1")
        endforeach()
        string(REGEX REPLACE ", \"count\": [0-9]+, \"last\": \\*, \"shortest\": \\*, \"longest\": \\*}" "}" steps "${steps}")
        string(FIND "${wanted}" "${steps}" place)
        if(NOT first STREQUAL wanted_first OR NOT place EQUAL 0 OR total LESS before)
            file(READ ${folder}/saved.${number}.jsonl text)
            message(FATAL_ERROR "in ${folder}, the save ${number}, after one of ${before} steps, is wrong:\n${text}")
        endif()
        if(total GREATER 4 AND total LESS 503)
            math(EXPR blinking_count "${blinking_count} + 1")
        endif()
        set(before ${total})
    endforeach()

    if(blinking_count EQUAL 0)
        message(FATAL_ERROR "in ${folder}, no save was made while the light was blinking")
    endif()
    message("${folder}: ${count} saves, ${blinking_count} while the light was blinking")
endfunction()

# Check a live program: what it printed, its last trace, and all those that it saved during the run.
function(check_live folder printed trace)
    check(${folder} "${printed}" "off after 500 blinks\nsaved [0-9]+ times during the run\n" 499 first)
    string(REGEX REPLACE ".*saved ([0-9]+) times.*" "\\1" count "${printed}")
    if(count EQUAL 0)
        message(FATAL_ERROR "in ${folder}, nothing was saved during the run")
    endif()
    check_saves(${folder} ${count})
    set(${trace} "${first}" PARENT_SCOPE)
endfunction()

# The example is copied, so that nothing is written beside its sources
file(REMOVE_RECURSE ${WORK})
file(COPY ${SOURCE}/examples/blink/c ${SOURCE}/examples/blink/python DESTINATION ${WORK}
    PATTERN build EXCLUDE PATTERN __pycache__ EXCLUDE PATTERN *.jsonl EXCLUDE)

run(${WORK} printed ${CMAKE_COMMAND} --install ${BUILD} --prefix ${WORK}/installed)
run(${WORK}/c printed ${CMAKE_COMMAND} -S . -B build -DCMAKE_PREFIX_PATH=${WORK}/installed -DCMAKE_C_COMPILER=${C_COMPILER}
    "-DCMAKE_C_FLAGS=${C_FLAGS} -Wall -Wextra -Werror -I${WORK}/installed/include -include ${SOURCE}/project/tests/examples/example_hooks.h")
run(${WORK}/c printed ${CMAKE_COMMAND} --build build)
run(${WORK}/c printed ./build/blink)
check(${WORK}/c "${printed}" "off after 100 blinks\n" 99 trace_of_c)
run(${WORK}/c printed ./build/blink_live)
check_live(${WORK}/c "${printed}" live_trace)
if(NOT trace_of_c STREQUAL live_trace)
    message(FATAL_ERROR "the live program describes another machine:\n${live_trace}")
endif()

if(CXX_COMPILER)
    foreach(program IN ITEMS main main_live)
        run(${WORK}/c printed ${CXX_COMPILER} -x c++ -Wall -Wextra -Werror -fsyntax-only -I${WORK}/installed/include ${program}.c blink.c)
    endforeach()
endif()

if(TOOL)
    run(${WORK}/c printed ${TOOL} --check blink.json)
endif()

if(PYTHON)
    set(ENV{PYTHONPATH} ${SOURCE}/python)
    set(ENV{PYTHONDONTWRITEBYTECODE} 1)
    run(${WORK}/python printed ${PYTHON} -m corstate.generate --check blink.json)
    run(${WORK}/python printed ${PYTHON} -c "${PYTHON_HOOKS}" run.py)
    check(${WORK}/python "${printed}" "off after 100 blinks\n" 99 trace_of_python)
    if(NOT trace_of_c STREQUAL trace_of_python)
        message(FATAL_ERROR "the machines differ:\n${trace_of_c}\n${trace_of_python}")
    endif()
    run(${WORK}/python printed ${PYTHON} -c "${PYTHON_HOOKS}" run_live.py)
    check_live(${WORK}/python "${printed}" live_trace)
else()
    message("no Python 3.9 or later: only the C version is checked")
endif()
