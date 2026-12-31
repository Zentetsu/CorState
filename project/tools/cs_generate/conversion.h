/*
 * File: conversion.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#ifndef CS_CONVERSION_H
#define CS_CONVERSION_H

#include "machine_file.h"
#include "sources.h"
#include "util.h"

/**
 * Rewrite with CS_ACTION and CS_EVALUATION the functions that a machine names and that are still written under their plain names:
 * void name(void), with or without extern "C" or a label. Only the declarator of each declaration and definition changes, from
 * its type to its label, and the #include of the library is added when it is missing. A function that has the label of the other system is
 * left as it is. Nothing is changed when one of the others cannot be written so, nor when there is nothing to do.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @param is_dry_run Whether to print the changes as a diff instead of writing them.
 * @return EXIT_DONE; EXIT_NOT_FOUND after messages when the library would still not find some functions; or EXIT_BAD_SOURCE
 * after a message: then no file has changed, unless another message says so.
 */
cs_exit_code_t csg_conversion_convert_functions(const cs_machine_file_t* machine, cs_system_t system, bool is_dry_run);

#endif /* CS_CONVERSION_H */
