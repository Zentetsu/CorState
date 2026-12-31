/*
 * File: util.h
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

#ifndef CS_UTIL_H
#define CS_UTIL_H

#include <stdbool.h>
#include <stddef.h>

#if defined(__GNUC__) || defined(__clang__)
#define CS_UTIL_PRINTF(fmt, first) __attribute__((format(printf, fmt, first)))
#else
#define CS_UTIL_PRINTF(fmt, first)
#endif

/* The exit codes of the command, also given back by its functions. */
typedef enum {
    EXIT_DONE = 0,        /* every function is there, or was created */
    EXIT_NOT_FOUND = 1,   /* the machine would not load: functions are missing, or cannot be found by their names */
    EXIT_USAGE = 2,       /* wrong command line */
    EXIT_BAD_MACHINE = 3, /* the machine file cannot be read, or is refused */
    EXIT_BAD_SOURCE = 4   /* a header or a source cannot be read, completed, converted or written */
} cs_exit_code_t;

/**
 * Print a message for the user on the error output, after the name of the command.
 * @param format The message, formatted as printf does, without a newline.
 */
void csg_util_print_message(const char* format, ...) CS_UTIL_PRINTF(1, 2);

/**
 * Make room for one more element at the end of an array. The program stops without memory.
 * @param array The array, or NULL when it is empty.
 * @param count The number of elements.
 * @param size The size of an element.
 * @return The array, which may have moved.
 */
void* csg_util_grow_array(void* array, size_t count, size_t size);

/**
 * Copy a part of a text. The program stops without memory.
 * @param text The start of the part.
 * @param length The length of the part.
 * @return The copy, to free.
 */
char* csg_util_copy_text(const char* text, size_t length);

/**
 * Create a text as printf does. The program stops without memory.
 * @param format The format.
 * @return The text, to free.
 */
char* csg_util_format_text(const char* format, ...) CS_UTIL_PRINTF(1, 2);

/**
 * Get the last part of a path.
 * @param path The path.
 * @return The name of the file, inside the path.
 */
const char* csg_util_get_file_name(const char* path);

#endif /* CS_UTIL_H */
