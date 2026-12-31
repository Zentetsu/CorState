/*
 * File: diff.c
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

#include "diff.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

#define CONTEXT 3 /* the number of lines printed around a change */

/* A text cut into lines. Each line ends where the next one starts, and the last element is the end of the text. */
typedef struct {
    const char** starts;
    size_t count;
} lines_t;

/* Lines that replace others. */
typedef struct {
    size_t old;
    size_t old_count;
    size_t new;
    size_t new_count;
} change_t;

/**
 * Cut a text into lines.
 * @param text The text.
 * @return The lines, whose array must be freed.
 */
static lines_t cut_lines(const char* text) {
    lines_t lines = {NULL, 0};

    while (*text != '\0') {
        lines.starts = (const char**)csg_util_grow_array(lines.starts, lines.count, sizeof(char*));
        lines.starts[lines.count] = text;
        lines.count++;
        text += strcspn(text, "\n");
        text += *text == '\n' ? 1 : 0;
    }

    lines.starts = (const char**)csg_util_grow_array(lines.starts, lines.count, sizeof(char*));
    lines.starts[lines.count] = text;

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
static bool is_same_line(const lines_t* before, size_t i, const lines_t* after, size_t j) {
    if (i >= before->count || j >= after->count) {
        return i == before->count && j == after->count;
    }

    size_t length = (size_t)(before->starts[i + 1] - before->starts[i]);

    return length == (size_t)(after->starts[j + 1] - after->starts[j]) && strncmp(before->starts[i], after->starts[j], length) == 0;
}

/**
 * Find how many lines were replaced from a place where the texts differ: the fewest after which they are the same again.
 * @param before The old lines.
 * @param after The new lines.
 * @param change The change, whose place is known, and which receives its size.
 */
static void measure_change(const lines_t* before, const lines_t* after, change_t* change) {
    for (size_t total = 1;; total++) {
        for (size_t old_count = 0; old_count <= total; old_count++) {
            if (is_same_line(before, change->old + old_count, after, change->new + total - old_count)) {
                change->old_count = old_count;
                change->new_count = total - old_count;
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
static void print_lines(char sign, const lines_t* lines, size_t first, size_t end) {
    for (size_t i = first; i < end; i++) {
        size_t length = (size_t)(lines->starts[i + 1] - lines->starts[i]);
        printf("%c%.*s", sign, (int)length, lines->starts[i]);

        if (lines->starts[i][length - 1] != '\n') {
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
static void print_hunk(const lines_t* before, const lines_t* after, const change_t* changes, size_t count) {
    const change_t* last = &changes[count - 1];
    size_t above = changes[0].old < CONTEXT ? changes[0].old : CONTEXT;
    size_t start = changes[0].old - above;
    size_t new_start = changes[0].new - above;
    size_t end = last->old + last->old_count;
    size_t below = before->count - end < CONTEXT ? before->count - end : CONTEXT;
    size_t old_count = end + below - start;
    size_t new_count = last->new + last->new_count + below - new_start;

    printf("@@ -%zu,%zu +%zu,%zu @@\n", start + (old_count > 0 ? 1 : 0), old_count, new_start + (new_count > 0 ? 1 : 0), new_count);

    for (size_t i = 0; i < count; i++) {
        print_lines(' ', before, start, changes[i].old);
        print_lines('-', before, changes[i].old, changes[i].old + changes[i].old_count);
        print_lines('+', after, changes[i].new, changes[i].new + changes[i].new_count);
        start = changes[i].old + changes[i].old_count;
    }

    print_lines(' ', before, end, end + below);
}

void csg_diff_print(const char* path, const char* old_text, const char* new_text) {
    lines_t before = cut_lines(old_text);
    lines_t after = cut_lines(new_text);
    change_t* changes = NULL;
    size_t count = 0;
    size_t first = 0;

    for (size_t i = 0, j = 0; i < before.count || j < after.count; i++, j++) {
        if (!is_same_line(&before, i, &after, j)) {
            change_t change = {i, 0, j, 0};
            measure_change(&before, &after, &change);
            changes = (change_t*)csg_util_grow_array(changes, count, sizeof(change_t));
            changes[count] = change;
            count++;
            i += change.old_count;
            j += change.new_count;
        }
    }

    if (count > 0) {
        printf("--- %s\n+++ %s\n", path, path);
    }

    for (size_t i = 0; i < count; i++) {
        if (i + 1 == count || changes[i + 1].old - changes[i].old - changes[i].old_count > (size_t)2 * CONTEXT) {
            print_hunk(&before, &after, &changes[first], i + 1 - first);
            first = i + 1;
        }
    }

    free(changes);
    free(before.starts);
    free(after.starts);
}
