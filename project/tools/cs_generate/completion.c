/*
 * File: completion.c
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

#include "completion.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

#define NO_PLACE SIZE_MAX

/* Lines to add at one place. */
typedef struct {
    size_t offset;
    const char* title; /* the comment that starts the section, or NULL when the file has it */
    const char* text;
    bool is_attached; /* no empty line before it: it follows the comment of its section, or another #include */
} insertion_t;

char* csg_completion_add_line(char* text, const char* line) {
    char* longer = text != NULL ? csg_util_format_text("%s\n%s\n", text, line) : csg_util_format_text("%s\n", line);

    free(text);

    return longer;
}

cs_region_t csg_completion_find_region(const cs_scan_t* scan, size_t size) {
    const cs_directive_t* directives = scan->directives;
    size_t count = scan->directive_count;
    cs_region_t whole = {0, size, 0};
    size_t first = 0;

    while (first < count && strcmp(directives[first].keyword, "pragma") == 0) {
        first++;
    }

    if (count < first + 3 || strncmp(directives[first].keyword, "if", 2) != 0 || strcmp(directives[first + 1].keyword, "define") != 0) {
        return whole;
    }

    char* name = csg_util_copy_text(directives[first + 1].argument, strcspn(directives[first + 1].argument, " \t(/"));
    bool is_guard = *name != '\0' && strstr(directives[first].argument, name) != NULL && strcmp(directives[first].keyword, "ifdef") != 0;
    free(name);

    for (size_t i = first + 1; i < count; i++) {
        is_guard = is_guard && (directives[i].depth == 0) == (i == count - 1);
    }

    if (!is_guard || scan->first_code < directives[first + 1].end || scan->last_code > directives[count - 1].start) {
        return whole;
    }

    cs_region_t inside = {directives[first + 1].end, directives[count - 1].start, 1};

    return inside;
}

/**
 * Find the first line where something can be added in a part of a file.
 * @param scan What the file contains.
 * @param start The start of the part.
 * @param region The region the line must be in.
 * @param end The end of the part.
 * @return The start of the line, or NO_PLACE.
 */
static size_t find_first_line(const cs_scan_t* scan, size_t start, const cs_region_t* region, size_t end) {
    for (size_t i = 0; i < scan->free_line_count; i++) {
        const cs_free_line_t* line = &scan->free_lines[i];

        if (line->depth == region->depth && line->offset >= start && line->offset <= end) {
            return line->offset;
        }
    }

    return NO_PLACE;
}

/**
 * Find the last line where something can be added in a region.
 * @param scan What the file contains.
 * @param region The region.
 * @return The start of the line, or NO_PLACE.
 */
static size_t find_last_line(const cs_scan_t* scan, const cs_region_t* region) {
    for (size_t i = scan->free_line_count; i > 0; i--) {
        const cs_free_line_t* line = &scan->free_lines[i - 1];

        if (line->depth == region->depth && line->offset >= region->start && line->offset <= region->end) {
            return line->offset;
        }
    }

    return NO_PLACE;
}

/**
 * Find a place in a section that the file already has: after its last declaration, or else after its comment.
 * @param scan What the file contains.
 * @param region The region of the declarations.
 * @param section The section.
 * @param insertion Receives the place, or NO_PLACE when the file has no such section.
 */
static void find_in_section(const cs_scan_t* scan, const cs_region_t* region, cs_section_t section, insertion_t* insertion) {
    insertion->offset = NO_PLACE;

    for (size_t i = 0; i < scan->marker_count && insertion->offset == NO_PLACE; i++) {
        const cs_marker_t* marker = &scan->markers[i];
        size_t end = i + 1 < scan->marker_count ? scan->markers[i + 1].start : region->end;

        if (marker->section != section || marker->start < region->start || marker->end > region->end) {
            continue;
        }

        insertion->offset = find_first_line(scan, marker->end, region, end);
        insertion->is_attached = true;

        for (size_t j = 0; j < scan->item_count; j++) {
            size_t place = scan->item_ends[j] > marker->end ? find_first_line(scan, scan->item_ends[j], region, end) : NO_PLACE;

            if (place != NO_PLACE) {
                insertion->offset = place;
                insertion->is_attached = false;
            }
        }
    }
}

/**
 * Find the place of an #include: after the last line of the preprocessor that comes before any declaration, or else at the
 * start of the file.
 * @param scan What the file contains.
 * @param region The region of the declarations.
 * @param insertion Receives the place, or NO_PLACE.
 */
static void find_include_place(const cs_scan_t* scan, const cs_region_t* region, insertion_t* insertion) {
    insertion->offset = find_first_line(scan, region->start, region, region->end);

    for (size_t i = 0; i < scan->directive_count; i++) {
        const cs_directive_t* directive = &scan->directives[i];
        size_t place = NO_PLACE;

        if (directive->start < scan->first_code && directive->depth == region->depth && directive->end >= region->start) {
            place = find_first_line(scan, directive->end, region, region->end);
        }
        if (place != NO_PLACE) {
            insertion->offset = place;
            insertion->is_attached = strcmp(directive->keyword, "include") == 0;
        }
    }
}

/**
 * Check whether a text ends with an empty line, or is empty.
 * @param text The text.
 * @param size Its size.
 * @return Whether it does.
 */
static bool ends_with_empty_line(const char* text, size_t size) {
    while (size > 0 && text[size - 1] != '\n') {
        if (strchr(" \t\r", text[size - 1]) == NULL) {
            return false;
        }
        size--;
    }

    if (size == 0) {
        return true;
    }

    size--;

    while (size > 0 && strchr(" \t\r", text[size - 1]) != NULL) {
        size--;
    }

    return size == 0 || text[size - 1] == '\n';
}

/**
 * Write lines with the newlines of a file.
 * @param stream Where to write them.
 * @param text The lines.
 * @param newline The newline of the file.
 */
static void write_lines(FILE* stream, const char* text, const char* newline) {
    for (; *text != '\0'; text++) {
        if (*text == '\n') {
            fputs(newline, stream);
        } else {
            fputc(*text, stream);
        }
    }
}

/**
 * Write an insertion, with the empty lines that separate it from its neighbours.
 * @param stream Where to write it: the new text of the file, which contains what comes before.
 * @param file The file.
 * @param insertion The insertion.
 * @param newline The newline of the file.
 */
static void write_insertion(FILE* stream, const cs_text_file_t* file, const insertion_t* insertion, const char* newline) {
    const char* after = file->text + insertion->offset;

    fflush(stream);

    if (file->new_size > 0 && file->new_text[file->new_size - 1] != '\n') {
        fputs(newline, stream);
        fflush(stream);
    }
    if (!insertion->is_attached && !ends_with_empty_line(file->new_text, file->new_size)) {
        fputs(newline, stream);
    }
    if (insertion->title != NULL) {
        fprintf(stream, "/* %s */%s", insertion->title, newline);
    }

    write_lines(stream, insertion->text, newline);

    if (*after != '\0' && after[strspn(after, " \t\r")] != '\n') {
        fputs(newline, stream);
    }
}

/**
 * Write the new content of a file.
 * @param file The file.
 * @param insertions The insertions, in the order of the file.
 * @param count Their number.
 */
static void write_new_text(cs_text_file_t* file, const insertion_t* insertions, size_t count) {
    const char* first_newline = strchr(file->text, '\n');
    const char* newline = first_newline != NULL && first_newline > file->text && first_newline[-1] == '\r' ? "\r\n" : "\n";
    FILE* stream = open_memstream(&file->new_text, &file->new_size);
    size_t written = 0;

    if (stream == NULL) {
        csg_util_print_message("no memory");
        exit(EXIT_BAD_SOURCE);
    }

    for (size_t i = 0; i < count; i++) {
        fwrite(file->text + written, 1, insertions[i].offset - written, stream);
        write_insertion(stream, file, &insertions[i], newline);
        written = insertions[i].offset;
    }

    fwrite(file->text + written, 1, file->size - written, stream);

    if (fclose(stream) != 0) {
        csg_util_print_message("no memory");
        exit(EXIT_BAD_SOURCE);
    }
}

/**
 * Add an insertion to a list kept in the order of the file. Those of the same place stay in the order they were added.
 * @param insertions The list, with room for one more.
 * @param count The number of insertions, which grows.
 * @param insertion The insertion.
 */
static void sort_insertion(insertion_t* insertions, size_t* count, insertion_t insertion) {
    size_t place = *count;

    while (place > 0 && insertions[place - 1].offset > insertion.offset) {
        insertions[place] = insertions[place - 1];
        place--;
    }

    insertions[place] = insertion;
    (*count)++;
}

bool csg_completion_complete_file(cs_text_file_t* file, const cs_scan_t* scan, const cs_additions_t* additions) {
    static const char* const titles[SECTION_COUNT] = {"VARIABLE DEFINITION", "STATE DEFINITION", "TRANSITION DEFINITION"};
    cs_region_t region = csg_completion_find_region(scan, file->size);
    insertion_t insertions[SECTION_COUNT + 1];
    size_t count = 0;

    if (additions->include != NULL) {
        insertion_t insertion = {NO_PLACE, NULL, additions->include, false};
        find_include_place(scan, &region, &insertion);
        sort_insertion(insertions, &count, insertion);
    }

    for (int section = 0; section < SECTION_COUNT; section++) {
        insertion_t insertion = {NO_PLACE, NULL, additions->sections[section], false};

        if (insertion.text == NULL) {
            continue;
        }

        find_in_section(scan, &region, (cs_section_t)section, &insertion);
        if (insertion.offset == NO_PLACE) {
            insertion.offset = find_last_line(scan, &region);
            insertion.title = titles[section];
            insertion.is_attached = false;
        }

        sort_insertion(insertions, &count, insertion);
    }

    if (count > 0 && (scan->problem != NULL || insertions[count - 1].offset == NO_PLACE)) {
        csg_util_print_message("%s:%zu: %s, so nothing can be added safely", file->path, scan->problem != NULL ? scan->problem_line : 1,
                               scan->problem != NULL ? scan->problem : "no line is outside of every declaration");
        return false;
    }

    if (count > 0) {
        write_new_text(file, insertions, count);
    }

    return true;
}

void csg_completion_free_additions(cs_additions_t* additions) {
    for (int section = 0; section < SECTION_COUNT; section++) {
        free(additions->sections[section]);
        additions->sections[section] = NULL;
    }

    free(additions->include);
    additions->include = NULL;
}
