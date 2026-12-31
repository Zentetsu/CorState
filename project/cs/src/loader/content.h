/*
 * File: content.h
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

#ifndef CS_CONTENT_H
#define CS_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "vendor/cjson/cJSON.h"

/* The rules of "File format" that cJSON does not check, so that every version of CorState reads a file in the same way. */

/* How deep objects and lists may be inside each other. The outermost object of the file is the level 1. */
#define CS_CONTENT_MAX_NESTING 64

/**
 * What a file may not contain, and where.
 */
typedef struct {
    const char* text; /* what is wrong, or NULL */
    size_t line;      /* from 1 */
    size_t column;    /* from 1, in characters */
} cs_text_problem_t;

/**
 * Read everything that is left in an open file.
 * @param file The file.
 * @param text Receives the content followed by a NUL character, to free, or NULL.
 * @param size Receives the size of the content.
 * @return Whether there was enough memory. An error of reading is left to ferror.
 */
bool cs_content_read(FILE* file, char** text, size_t* size);

/**
 * Get the length of the first character of a text in UTF-8, as RFC 3629 defines it: neither longer than needed, nor half of a
 * pair of UTF-16, nor above U+10FFFF.
 * @param characters The text.
 * @param size The number of bytes left, 1 at least.
 * @return The number of bytes, or 0 when they are not UTF-8.
 */
size_t cs_content_get_character_length(const char* characters, size_t size);

/**
 * Check that a text is strict JSON (RFC 8259) in UTF-8, without a NUL character, even escaped, and nested in CS_CONTENT_MAX_NESTING levels
 * at most. Nothing is left to what cJSON tolerates: it reads only texts that are accepted here.
 * @param text The content, followed by a NUL character.
 * @param size The size of the content.
 * @return The first problem, bytes that are not UTF-8 and NUL characters before any other, or a text of NULL.
 */
cs_text_problem_t cs_content_find_text_problem(const char* text, size_t size);

/**
 * Read a text as JSON. Several threads can do it at the same time, although cJSON keeps the place of its last error in a
 * variable shared by all of them: only one at a time is let in (B19).
 * @param text The text, followed by a NUL character, in which cs_content_find_text_problem found nothing.
 * @return The content, to delete, or NULL without memory.
 */
cJSON* cs_content_parse_text(const char* text);

/**
 * Find a key that appears twice in the same object, anywhere in a file.
 * @param root The whole content.
 * @param key Receives the key, or NULL.
 * @return Whether there was enough memory.
 */
bool cs_content_find_repeated_key(const cJSON* root, const char** key);

/**
 * Find a name used both as an action and as an evaluation.
 * @param states The description of the states.
 * @param transitions The description of the transitions.
 * @param name Receives the name, or NULL.
 * @return Whether there was enough memory.
 */
bool cs_content_find_shared_name(const cJSON* states, const cJSON* transitions, const char** name);

/**
 * Check whether a text is a plain function name: ASCII letters, digits and _, not starting with a digit.
 * @param name The text.
 * @return Whether it is one.
 */
bool cs_content_is_function_name(const char* name);

#endif /* CS_CONTENT_H */
