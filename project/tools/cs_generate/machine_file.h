/*
 * File: machine_file.h
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Thu Dec 31 2026
 * Modified By: Zentetsu
 *
 * ----
 *
 * Project: CorState
 * Copyright (c) 2026 Zentetsu
 *
 * ----
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * ----
 * HISTORY:
 * Date      	By	Comments
 * ----------	---	---------------------------------------------------------
 */

#ifndef CS_MACHINE_FILE_H
#define CS_MACHINE_FILE_H

#include <stdbool.h>
#include <stddef.h>

#include "machine/state_machine.h"
#include "util.h"

/* A function named by the machine. */
typedef struct {
    const char* name;
    bool is_action; /* or else an evaluation */
} cs_function_name_t;

/* What the tool needs from a machine file. The texts belong to sm. */
typedef struct {
    cs_state_machine_t* sm;
    const char* header_path;
    const char* source_path;
    const char** listed_paths; /* the files of the key "sources", which are read and never completed */
    size_t listed_count;
    bool is_cpp;                   /* the header or the source is in C++ */
    bool is_source_cpp;            /* the source is compiled as C++, which changes the names of the functions */
    cs_function_name_t* functions; /* once each: the actions, then the evaluations, in file order */
    size_t function_count;
    const cJSON* variables; /* NULL when there is none */
} cs_machine_file_t;

/**
 * Load a machine with the reader and the checks of the library, except that no function has to exist.
 * @param machine The machine to fill.
 * @param path The path to the JSON file.
 * @param is_outside_allowed Whether the files that it names may be out of the current folder. A machine file may come from
 * anywhere, and must not choose which files of the user are read or written.
 * @return EXIT_DONE, or EXIT_BAD_MACHINE after a message.
 */
cs_exit_code_t csg_machine_file_load(cs_machine_file_t* machine, const char* path, bool is_outside_allowed);

/**
 * Check whether a name can be given to a function or to a variable.
 * @param name The name.
 * @param is_cpp Whether it is for C++, or for C.
 * @return Whether it is an identifier, but neither a keyword nor main.
 */
bool csg_machine_file_is_usable_name(const char* name, bool is_cpp);

/**
 * Free what a machine file contains.
 * @param machine The machine.
 */
void csg_machine_file_free(cs_machine_file_t* machine);

#endif /* CS_MACHINE_FILE_H */
