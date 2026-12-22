/*
 * File: content.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#ifndef CONTENT_H
#define CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "vendor/cjson/cJSON.h"

/* The rules of "File format" that cJSON does not check, so that every version of CorState reads a file in the same way. */

/**
 * Read everything that is left in an open file.
 * @param file The file.
 * @param text Receives the content followed by a NUL character, to free, or NULL.
 * @param size Receives the size of the content.
 * @return Whether there was enough memory. An error of reading is left to ferror.
 */
bool readContent(FILE* file, char** text, size_t* size);

/**
 * Find what a file may not contain, before it is read as JSON: bytes that are not UTF-8, or a NUL character.
 * @param text The content, followed by a NUL character.
 * @param size The size of the content.
 * @return What is wrong, to follow the name of the file, or NULL.
 */
const char* findTextProblem(const char* text, size_t size);

/**
 * Read a text as JSON. Several threads can do it at the same time, although cJSON keeps the place of its last error in a
 * variable shared by all of them: only one at a time is let in (B19).
 * @param text The text, followed by a NUL character.
 * @return The content, to delete, or NULL when it is not JSON or without memory.
 */
cJSON* parseText(const char* text);

/**
 * Find a key that appears twice in the same object, anywhere in a file.
 * @param root The whole content.
 * @param key Receives the key, or NULL.
 * @return Whether there was enough memory.
 */
bool findRepeatedKey(const cJSON* root, const char** key);

/**
 * Find a name used both as an action and as an evaluation.
 * @param states The description of the states.
 * @param transitions The description of the transitions.
 * @param name Receives the name, or NULL.
 * @return Whether there was enough memory.
 */
bool findSharedName(const cJSON* states, const cJSON* transitions, const char** name);

/**
 * Check whether a text is a plain function name: ASCII letters, digits and _, not starting with a digit.
 * @param name The text.
 * @return Whether it is one.
 */
bool isFunctionName(const char* name);

#endif /* CONTENT_H */
