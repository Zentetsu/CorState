/*
 * File: diff.c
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

#include "diff.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

#define CONTEXT 3 /* the number of lines printed around a change */

/* A text cut into lines. Each line ends where the next one starts, and the last element is the end of the text. */
typedef struct Lines {
    const char** m_starts;
    size_t m_count;
} Lines;

/* Lines that replace others. */
typedef struct Change {
    size_t m_old;
    size_t m_oldCount;
    size_t m_new;
    size_t m_newCount;
} Change;

/**
 * Cut a text into lines.
 * @param text The text.
 * @return The lines, whose array must be freed.
 */
static Lines cutLines(const char* text) {
    Lines lines = {NULL, 0};

    while (*text != '\0') {
        lines.m_starts = (const char**)growArray(lines.m_starts, lines.m_count, sizeof(char*));
        lines.m_starts[lines.m_count] = text;
        lines.m_count++;
        text += strcspn(text, "\n");
        text += *text == '\n' ? 1 : 0;
    }

    lines.m_starts = (const char**)growArray(lines.m_starts, lines.m_count, sizeof(char*));
    lines.m_starts[lines.m_count] = text;

    return lines;
}

/**
 * Check whether a line of each text are the same. The lines that follow the last ones are the same too.
 * @param before The old lines.
 * @param i The number of the old line.
 * @param after The new lines.
 * @param j The number of the new line.
 * @return Whether they are.
 */
static bool isSameLine(const Lines* before, size_t i, const Lines* after, size_t j) {
    if (i >= before->m_count || j >= after->m_count) {
        return i == before->m_count && j == after->m_count;
    }

    size_t length = (size_t)(before->m_starts[i + 1] - before->m_starts[i]);

    return length == (size_t)(after->m_starts[j + 1] - after->m_starts[j]) && strncmp(before->m_starts[i], after->m_starts[j], length) == 0;
}

/**
 * Find how many lines were replaced from a place where the texts differ: the fewest after which they are the same again.
 * @param before The old lines.
 * @param after The new lines.
 * @param change The change, whose place is known, and which receives its size.
 */
static void measureChange(const Lines* before, const Lines* after, Change* change) {
    for (size_t total = 1;; total++) {
        for (size_t oldCount = 0; oldCount <= total; oldCount++) {
            if (isSameLine(before, change->m_old + oldCount, after, change->m_new + total - oldCount)) {
                change->m_oldCount = oldCount;
                change->m_newCount = total - oldCount;
                return;
            }
        }
    }
}

/**
 * Print lines with the sign that starts them in a diff.
 * @param sign The sign.
 * @param lines The lines.
 * @param first The first one.
 * @param end The one after the last.
 */
static void printLines(char sign, const Lines* lines, size_t first, size_t end) {
    for (size_t i = first; i < end; i++) {
        size_t length = (size_t)(lines->m_starts[i + 1] - lines->m_starts[i]);
        printf("%c%.*s", sign, (int)length, lines->m_starts[i]);

        if (lines->m_starts[i][length - 1] != '\n') {
            puts("\n\\ No newline at end of file");
        }
    }
}

/**
 * Print changes that are close to each other, with the lines around them.
 * @param before The old lines.
 * @param after The new lines.
 * @param changes The changes.
 * @param count Their number.
 */
static void printHunk(const Lines* before, const Lines* after, const Change* changes, size_t count) {
    const Change* last = &changes[count - 1];
    size_t above = changes[0].m_old < CONTEXT ? changes[0].m_old : CONTEXT;
    size_t start = changes[0].m_old - above;
    size_t newStart = changes[0].m_new - above;
    size_t end = last->m_old + last->m_oldCount;
    size_t below = before->m_count - end < CONTEXT ? before->m_count - end : CONTEXT;
    size_t oldCount = end + below - start;
    size_t newCount = last->m_new + last->m_newCount + below - newStart;

    printf("@@ -%zu,%zu +%zu,%zu @@\n", start + (oldCount > 0 ? 1 : 0), oldCount, newStart + (newCount > 0 ? 1 : 0), newCount);

    for (size_t i = 0; i < count; i++) {
        printLines(' ', before, start, changes[i].m_old);
        printLines('-', before, changes[i].m_old, changes[i].m_old + changes[i].m_oldCount);
        printLines('+', after, changes[i].m_new, changes[i].m_new + changes[i].m_newCount);
        start = changes[i].m_old + changes[i].m_oldCount;
    }

    printLines(' ', before, end, end + below);
}

void printDiff(const char* path, const char* oldText, const char* newText) {
    Lines before = cutLines(oldText);
    Lines after = cutLines(newText);
    Change* changes = NULL;
    size_t count = 0;
    size_t first = 0;

    for (size_t i = 0, j = 0; i < before.m_count || j < after.m_count; i++, j++) {
        if (!isSameLine(&before, i, &after, j)) {
            Change change = {i, 0, j, 0};
            measureChange(&before, &after, &change);
            changes = (Change*)growArray(changes, count, sizeof(Change));
            changes[count] = change;
            count++;
            i += change.m_oldCount;
            j += change.m_newCount;
        }
    }

    if (count > 0) {
        printf("--- %s\n+++ %s\n", path, path);
    }

    for (size_t i = 0; i < count; i++) {
        if (i + 1 == count || changes[i + 1].m_old - changes[i].m_old - changes[i].m_oldCount > (size_t)2 * CONTEXT) {
            printHunk(&before, &after, &changes[first], i + 1 - first);
            first = i + 1;
        }
    }

    free(changes);
    free(before.m_starts);
    free(after.m_starts);
}
