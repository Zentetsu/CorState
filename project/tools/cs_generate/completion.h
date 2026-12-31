/*
 * File: completion.h
 * Created Date: Tuesday, December 22nd 2026, 4:43:40 pm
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

#ifndef CS_COMPLETION_H
#define CS_COMPLETION_H

#include "scanner.h"
#include "text_file.h"

/* What to add to a header or to a source. Each text is one or more whole lines, separated by empty ones, or NULL. */
typedef struct {
    char* sections[SECTION_COUNT];
    char* include; /* a line #include */
} cs_additions_t;

/* Where declarations can go in a file. */
typedef struct {
    size_t start;
    size_t end;
    size_t depth; /* the number of #if open: 1 in the guard of a header, or else 0 */
} cs_region_t;

/**
 * Find the part of a file inside its guard, #ifndef X, #define X and the last #endif. Without a guard, it is the whole file.
 * @param scan What the file contains.
 * @param size The size of the file.
 * @return The part.
 */
cs_region_t csg_completion_find_region(const cs_scan_t* scan, size_t size);

/**
 * Add lines to the end of a text, after an empty line.
 * @param text The text, or NULL when there is none yet. It is freed or changed.
 * @param line The line, without a newline.
 * @return The new text, to free.
 */
char* csg_completion_add_line(char* text, const char* line);

/**
 * Work out the new content of a file. Everything that it contains stays where it is: lines are only added between two others,
 * with the newlines that the file uses. A section goes after the last declaration that follows its comment. Without this
 * comment, it goes with it before the #endif that ends a header, or at the end of the file.
 * @param file The file, whose new content is set when there is something to add.
 * @param scan What its text contains.
 * @param additions What to add.
 * @return Whether there is a safe place for each addition; if not, a message was printed.
 */
bool csg_completion_complete_file(cs_text_file_t* file, const cs_scan_t* scan, const cs_additions_t* additions);

/**
 * Free additions.
 * @param additions The additions.
 */
void csg_completion_free_additions(cs_additions_t* additions);

#endif /* CS_COMPLETION_H */
