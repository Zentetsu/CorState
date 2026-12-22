/*
 * File: completion.c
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

#include "completion.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

#define NO_PLACE SIZE_MAX

/* Lines to add at one place. */
typedef struct Insertion {
    size_t m_offset;
    const char* m_title; /* the comment that starts the section, or NULL when the file has it */
    const char* m_text;
    bool m_isAttached; /* no empty line before it: it follows the comment of its section, or another #include */
} Insertion;

/* Where declarations can go in a file. */
typedef struct Region {
    size_t m_start;
    size_t m_end;
    size_t m_depth; /* the number of #if open: 1 in the guard of a header, or else 0 */
} Region;

char* addLine(char* text, const char* line) {
    char* longer = text != NULL ? formatText("%s\n%s\n", text, line) : formatText("%s\n", line);

    free(text);

    return longer;
}

/**
 * Find the part of a file inside its guard, #ifndef X, #define X and the last #endif. Without a guard, it is the whole file.
 * @param scan What the file contains.
 * @param size The size of the file.
 * @return The part.
 */
static Region findRegion(const Scan* scan, size_t size) {
    const Directive* directives = scan->m_directives;
    size_t count = scan->m_directiveCount;
    Region whole = {0, size, 0};
    size_t first = 0;

    while (first < count && strcmp(directives[first].m_keyword, "pragma") == 0) {
        first++;
    }

    if (count < first + 3 || strncmp(directives[first].m_keyword, "if", 2) != 0 || strcmp(directives[first + 1].m_keyword, "define") != 0) {
        return whole;
    }

    char* name = copyText(directives[first + 1].m_argument, strcspn(directives[first + 1].m_argument, " \t(/"));
    bool isGuard = *name != '\0' && strstr(directives[first].m_argument, name) != NULL && strcmp(directives[first].m_keyword, "ifdef") != 0;
    free(name);

    for (size_t i = first + 1; i < count; i++) {
        isGuard = isGuard && (directives[i].m_depth == 0) == (i == count - 1);
    }

    if (!isGuard || scan->m_firstCode < directives[first + 1].m_end || scan->m_lastCode > directives[count - 1].m_start) {
        return whole;
    }

    Region inside = {directives[first + 1].m_end, directives[count - 1].m_start, 1};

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
static size_t findFirstLine(const Scan* scan, size_t start, const Region* region, size_t end) {
    for (size_t i = 0; i < scan->m_freeLineCount; i++) {
        const FreeLine* line = &scan->m_freeLines[i];

        if (line->m_depth == region->m_depth && line->m_offset >= start && line->m_offset <= end) {
            return line->m_offset;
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
static size_t findLastLine(const Scan* scan, const Region* region) {
    for (size_t i = scan->m_freeLineCount; i > 0; i--) {
        const FreeLine* line = &scan->m_freeLines[i - 1];

        if (line->m_depth == region->m_depth && line->m_offset >= region->m_start && line->m_offset <= region->m_end) {
            return line->m_offset;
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
static void findInSection(const Scan* scan, const Region* region, Section section, Insertion* insertion) {
    insertion->m_offset = NO_PLACE;

    for (size_t i = 0; i < scan->m_markerCount && insertion->m_offset == NO_PLACE; i++) {
        const Marker* marker = &scan->m_markers[i];
        size_t end = i + 1 < scan->m_markerCount ? scan->m_markers[i + 1].m_start : region->m_end;

        if (marker->m_section != section || marker->m_start < region->m_start || marker->m_end > region->m_end) {
            continue;
        }

        insertion->m_offset = findFirstLine(scan, marker->m_end, region, end);
        insertion->m_isAttached = true;

        for (size_t j = 0; j < scan->m_itemCount; j++) {
            size_t place = scan->m_itemEnds[j] > marker->m_end ? findFirstLine(scan, scan->m_itemEnds[j], region, end) : NO_PLACE;

            if (place != NO_PLACE) {
                insertion->m_offset = place;
                insertion->m_isAttached = false;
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
static void findIncludePlace(const Scan* scan, const Region* region, Insertion* insertion) {
    insertion->m_offset = findFirstLine(scan, region->m_start, region, region->m_end);

    for (size_t i = 0; i < scan->m_directiveCount; i++) {
        const Directive* directive = &scan->m_directives[i];
        size_t place = NO_PLACE;

        if (directive->m_start < scan->m_firstCode && directive->m_depth == region->m_depth && directive->m_end >= region->m_start) {
            place = findFirstLine(scan, directive->m_end, region, region->m_end);
        }
        if (place != NO_PLACE) {
            insertion->m_offset = place;
            insertion->m_isAttached = strcmp(directive->m_keyword, "include") == 0;
        }
    }
}

/**
 * Check whether a text ends with an empty line, or is empty.
 * @param text The text.
 * @param size Its size.
 * @return Whether it does.
 */
static bool endsWithEmptyLine(const char* text, size_t size) {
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
static void writeLines(FILE* stream, const char* text, const char* newline) {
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
static void writeInsertion(FILE* stream, const TextFile* file, const Insertion* insertion, const char* newline) {
    const char* after = file->m_text + insertion->m_offset;

    fflush(stream);

    if (file->m_newSize > 0 && file->m_newText[file->m_newSize - 1] != '\n') {
        fputs(newline, stream);
        fflush(stream);
    }
    if (!insertion->m_isAttached && !endsWithEmptyLine(file->m_newText, file->m_newSize)) {
        fputs(newline, stream);
    }
    if (insertion->m_title != NULL) {
        fprintf(stream, "/* %s */%s", insertion->m_title, newline);
    }

    writeLines(stream, insertion->m_text, newline);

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
static void writeNewText(TextFile* file, const Insertion* insertions, size_t count) {
    const char* firstNewline = strchr(file->m_text, '\n');
    const char* newline = firstNewline != NULL && firstNewline > file->m_text && firstNewline[-1] == '\r' ? "\r\n" : "\n";
    FILE* stream = open_memstream(&file->m_newText, &file->m_newSize);
    size_t written = 0;

    if (stream == NULL) {
        printMessage("no memory");
        exit(EXIT_BAD_SOURCE);
    }

    for (size_t i = 0; i < count; i++) {
        fwrite(file->m_text + written, 1, insertions[i].m_offset - written, stream);
        writeInsertion(stream, file, &insertions[i], newline);
        written = insertions[i].m_offset;
    }

    fwrite(file->m_text + written, 1, file->m_size - written, stream);

    if (fclose(stream) != 0) {
        printMessage("no memory");
        exit(EXIT_BAD_SOURCE);
    }
}

/**
 * Add an insertion to a list kept in the order of the file. Those of the same place stay in the order they were added.
 * @param insertions The list, with room for one more.
 * @param count The number of insertions, which grows.
 * @param insertion The insertion.
 */
static void sortInsertion(Insertion* insertions, size_t* count, Insertion insertion) {
    size_t place = *count;

    while (place > 0 && insertions[place - 1].m_offset > insertion.m_offset) {
        insertions[place] = insertions[place - 1];
        place--;
    }

    insertions[place] = insertion;
    (*count)++;
}

bool completeFile(TextFile* file, const Scan* scan, const Additions* additions) {
    static const char* const titles[SECTION_COUNT] = {"VARIABLE DEFINITION", "STATE DEFINITION", "TRANSITION DEFINITION"};
    Region region = findRegion(scan, file->m_size);
    Insertion insertions[SECTION_COUNT + 1];
    size_t count = 0;

    if (additions->m_include != NULL) {
        Insertion insertion = {NO_PLACE, NULL, additions->m_include, false};
        findIncludePlace(scan, &region, &insertion);
        sortInsertion(insertions, &count, insertion);
    }

    for (int section = 0; section < SECTION_COUNT; section++) {
        Insertion insertion = {NO_PLACE, NULL, additions->m_sections[section], false};

        if (insertion.m_text == NULL) {
            continue;
        }

        findInSection(scan, &region, (Section)section, &insertion);
        if (insertion.m_offset == NO_PLACE) {
            insertion.m_offset = findLastLine(scan, &region);
            insertion.m_title = titles[section];
            insertion.m_isAttached = false;
        }

        sortInsertion(insertions, &count, insertion);
    }

    if (count > 0 && (scan->m_problem != NULL || insertions[count - 1].m_offset == NO_PLACE)) {
        printMessage("%s:%zu: %s, so nothing can be added safely", file->m_path, scan->m_problem != NULL ? scan->m_problemLine : 1,
                     scan->m_problem != NULL ? scan->m_problem : "no line is outside of every declaration");
        return false;
    }

    if (count > 0) {
        writeNewText(file, insertions, count);
    }

    return true;
}

void freeAdditions(Additions* additions) {
    for (int section = 0; section < SECTION_COUNT; section++) {
        free(additions->m_sections[section]);
        additions->m_sections[section] = NULL;
    }

    free(additions->m_include);
    additions->m_include = NULL;
}
