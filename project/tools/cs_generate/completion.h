/*
 * File: completion.h
 * Created Date: Tuesday, December 22nd 2026, 4:43:40 pm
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

#ifndef COMPLETION_H
#define COMPLETION_H

#include "scanner.h"
#include "textFile.h"

/* What to add to a header or to a source. Each text is one or more whole lines, separated by empty ones, or NULL. */
typedef struct Additions {
    char* m_sections[SECTION_COUNT];
    char* m_include; /* a line #include */
} Additions;

/* Where declarations can go in a file. */
typedef struct Region {
    size_t m_start;
    size_t m_end;
    size_t m_depth; /* the number of #if open: 1 in the guard of a header, or else 0 */
} Region;

/**
 * Find the part of a file inside its guard, #ifndef X, #define X and the last #endif. Without a guard, it is the whole file.
 * @param scan What the file contains.
 * @param size The size of the file.
 * @return The part.
 */
Region findRegion(const Scan* scan, size_t size);

/**
 * Add lines to the end of a text, after an empty line.
 * @param text The text, or NULL when there is none yet. It is freed or changed.
 * @param line The line, without a newline.
 * @return The new text, to free.
 */
char* addLine(char* text, const char* line);

/**
 * Work out the new content of a file. Everything that it contains stays where it is: lines are only added between two others,
 * with the newlines that the file uses. A section goes after the last declaration that follows its comment. Without this
 * comment, it goes with it before the #endif that ends a header, or at the end of the file.
 * @param file The file, whose new content is set when there is something to add.
 * @param scan What its text contains.
 * @param additions What to add.
 * @return Whether there is a safe place for each addition; if not, a message was printed.
 */
bool completeFile(TextFile* file, const Scan* scan, const Additions* additions);

/**
 * Free additions.
 * @param additions The additions.
 */
void freeAdditions(Additions* additions);

#endif /* COMPLETION_H */
