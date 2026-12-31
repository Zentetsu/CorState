/*
 * File: machineFile.h
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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

#ifndef MACHINE_FILE_H
#define MACHINE_FILE_H

#include <stdbool.h>
#include <stddef.h>

#include "machine/stateMachine.h"
#include "util.h"

/* A function named by the machine. */
typedef struct FunctionName {
    const char* m_name;
    bool m_isAction; /* or else an evaluation */
} FunctionName;

/* What the tool needs from a machine file. The texts belong to m_sm. */
typedef struct MachineFile {
    StateMachine* m_sm;
    const char* m_headerPath;
    const char* m_sourcePath;
    const char** m_listedPaths; /* the files of the key "sources", which are read and never completed */
    size_t m_listedCount;
    bool m_isCpp;              /* the header or the source is in C++ */
    bool m_isSourceCpp;        /* the source is compiled as C++, which changes the names of the functions */
    FunctionName* m_functions; /* once each: the actions, then the evaluations, in file order */
    size_t m_functionCount;
    const cJSON* m_variables; /* NULL when there is none */
} MachineFile;

/**
 * Load a machine with the reader and the checks of the library, except that no function has to exist.
 * @param machine The machine to fill.
 * @param path The path to the JSON file.
 * @param isOutsideAllowed Whether the files that it names may be out of the current folder. A machine file may come from
 * anywhere, and must not choose which files of the user are read or written.
 * @return EXIT_DONE, or EXIT_BAD_MACHINE after a message.
 */
ExitCode loadMachineFile(MachineFile* machine, const char* path, bool isOutsideAllowed);

/**
 * Check whether a name can be given to a function or to a variable.
 * @param name The name.
 * @param isCpp Whether it is for C++, or for C.
 * @return Whether it is an identifier, but neither a keyword nor main.
 */
bool isUsableName(const char* name, bool isCpp);

/**
 * Free what a machine file contains.
 * @param machine The machine.
 */
void freeMachineFile(MachineFile* machine);

#endif /* MACHINE_FILE_H */
