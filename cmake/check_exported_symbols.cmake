# File: checkExportedSymbols.cmake
# Created Date: Tuesday, December 22nd 2026, 3:37:42 pm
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

# The shared library exports only the public API: functions named cs<Name>. An internal function that is exported by
# mistake, cJSON included, fails here.
#
# Usage: cmake -DNM=<nm> -DLIBRARY=<path to the shared library> -DSYSTEM=<CMAKE_SYSTEM_NAME> -P checkExportedSymbols.cmake

if(SYSTEM STREQUAL "Darwin")
    set(nm_args -gU)                 # global, defined; names carry a leading underscore
else()
    set(nm_args -D --defined-only)   # the dynamic symbol table: what other programs can link against
endif()

execute_process(COMMAND ${NM} ${nm_args} ${LIBRARY}
                OUTPUT_VARIABLE output ERROR_VARIABLE errors RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "nm failed on ${LIBRARY}: ${errors}")
endif()

set(exported "")
set(refused "")

string(REPLACE "\n" ";" lines "${output}")
foreach(line IN LISTS lines)
    # "<address> <type> <name>"
    if(NOT line MATCHES "^[0-9a-fA-F]* *([A-Za-z]) (.+)$")
        continue()
    endif()
    set(type "${CMAKE_MATCH_1}")
    set(name "${CMAKE_MATCH_2}")
    if(SYSTEM STREQUAL "Darwin")
        string(REGEX REPLACE "^_" "" name "${name}")
    endif()
    if(name MATCHES "^_" OR type MATCHES "^[wWU]$")
        continue()                   # toolchain symbols (_init, __bss_start...) and weak or undefined ones
    endif()
    list(APPEND exported "${name}")
    if(NOT name MATCHES "^cs[A-Z]")
        list(APPEND refused "${name}")
    endif()
endforeach()

list(LENGTH exported count)
if(count EQUAL 0)
    message(FATAL_ERROR "no exported symbol found in ${LIBRARY}")
endif()
if(refused)
    message(FATAL_ERROR "exported but not public — internal functions must be static or hidden: ${refused}")
endif()
message(STATUS "exported (${count}): ${exported}")
