/*
 * File: generator.h
 * Created Date: Tuesday, December 22nd 2026, 4:44:54 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Tue Dec 22 2026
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

#ifndef GENERATOR_H
#define GENERATOR_H

#include "machineFile.h"
#include "util.h"

/**
 * Create the functions that a machine names and that its header or its source does not have (B20).
 * @param machine The machine.
 * @return EXIT_DONE, or EXIT_BAD_SOURCE after a message: then no file has changed.
 */
ExitCode createFunctions(const MachineFile* machine);

/**
 * Print the functions that createFunctions would create, one for each line, on the standard output. Nothing is written.
 * @param machine The machine.
 * @return EXIT_DONE when none is missing, EXIT_MISSING, or EXIT_BAD_SOURCE after a message.
 */
ExitCode listMissingFunctions(const MachineFile* machine);

#endif /* GENERATOR_H */
