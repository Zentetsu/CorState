/*
 * File: conversion.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Fri Dec 25 2026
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

#ifndef CONVERSION_H
#define CONVERSION_H

#include "machineFile.h"
#include "sources.h"
#include "util.h"

/**
 * Rewrite with CS_ACTION and CS_EVALUATION the functions that a machine names and that are still written under their plain names:
 * void name(void), with or without extern "C" or a label. Only the declarator of each declaration and definition changes, from
 * its type to its label, and the #include of the library is added when it is missing. A function that has the label of the other system is
 * left as it is. Nothing is changed when one of the others cannot be written so, nor when there is nothing to do.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @param isDryRun Whether to print the changes as a diff instead of writing them.
 * @return EXIT_DONE; EXIT_NOT_FOUND after messages when the library would still not find some functions; or EXIT_BAD_SOURCE
 * after a message: then no file has changed, unless another message says so.
 */
ExitCode convertFunctions(const MachineFile* machine, System system, bool isDryRun);

#endif /* CONVERSION_H */
