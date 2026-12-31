/*
 * File: tool_runner.h
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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

#ifndef CS_TOOL_RUNNER_H
#define CS_TOOL_RUNNER_H

#include <stdbool.h>

/* What starts the symbols of C on the system of the tests, and so a label written by hand, and the names of both systems. */
#ifdef __APPLE__
#define HOST_UNDERSCORE "_"
#define HOST_SYSTEM "macos"
#define FOREIGN_SYSTEM "linux"
#else
#define HOST_UNDERSCORE ""
#define HOST_SYSTEM "linux"
#define FOREIGN_SYSTEM "macos"
#endif

/**
 * Create an empty folder for a test, alone in another one, so that a test can also look at what is outside. The program stops when it cannot be created.
 */
void cs_tool_runner_open_folder(void);

/**
 * Remove the folder of the test and the one around it.
 */
void cs_tool_runner_close_folder(void);

/**
 * Write a file in the folder of the test. The program stops when it cannot be written.
 * @param name The name of the file.
 * @param text Its content.
 */
void cs_tool_runner_put_file(const char* name, const char* text);

/**
 * Read a file of the folder of the test. The text is valid until the same file, or four others, are read.
 * @param name The name of the file.
 * @return Its content, or NULL when it does not exist.
 */
const char* cs_tool_runner_get_file(const char* name);

/**
 * Write a machine file, machine.json, of one state and two transitions.
 * @param header The path to the header.
 * @param source The path to the source.
 * @param action The action of the state.
 * @param in The evaluation of the initial transition.
 * @param out The evaluation of the final transition.
 */
void cs_tool_runner_put_machine(const char* header, const char* source, const char* action, const char* in, const char* out);

/**
 * Run a command in the folder of the test.
 * @param command The command; its outputs go to the files output and errors.
 * @return Its exit code, or -1 when it was killed.
 */
int cs_tool_runner_run_command(const char* command);

/**
 * Run cs_generate in the folder of the test.
 * @param arguments The arguments.
 * @return Its exit code, or -1 when it was killed.
 */
int cs_tool_runner_run_tool(const char* arguments);

#endif /* CS_TOOL_RUNNER_H */
