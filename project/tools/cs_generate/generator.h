/*
 * File: generator.h
 * Created Date: Tuesday, December 22nd 2026, 4:44:54 pm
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

#ifndef CS_GENERATOR_H
#define CS_GENERATOR_H

#include "machine_file.h"
#include "sources.h"
#include "util.h"

/**
 * Create the functions and the variables that a machine names and that no file has yet, in its header and its source (B20). The functions that exist but
 * that the library would not find are told on the error output, and never changed.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @return EXIT_DONE; EXIT_NOT_FOUND when such functions remain; or EXIT_BAD_SOURCE after a message: then no file has changed,
 * unless another message says so.
 */
cs_exit_code_t csg_generator_create_functions(const cs_machine_file_t* machine, cs_system_t system);

/**
 * Print the functions that the library would not find, on the standard output: one for each line, with its name, a tab and the
 * reason. The variables that no file has come after them, with the word variable, and never change the exit code: loading does not
 * need them. Nothing is written.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @return EXIT_DONE when every function is found, EXIT_NOT_FOUND, or EXIT_BAD_SOURCE after a message.
 */
cs_exit_code_t csg_generator_check_machine(const cs_machine_file_t* machine, cs_system_t system);

#endif /* CS_GENERATOR_H */
