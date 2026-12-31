/*
 * File: scanner.h
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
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

#ifndef CS_SCANNER_H
#define CS_SCANNER_H

#include <stdbool.h>
#include <stddef.h>

/* The parts of a header or of a source, each after a comment such as STATE DEFINITION. */
typedef enum { SECTION_VARIABLE, SECTION_STATE, SECTION_TRANSITION, SECTION_COUNT } cs_section_t;

/* The macros of corstate.h. */
typedef enum { MACRO_NONE, MACRO_ACTION, MACRO_EVALUATION } cs_function_macro_t;

/* The parts of a label are joined in one text. A name that the preprocessor replaces is between two CS_SCANNER_PART_NAME. What may be there or not, such as the
 * argument of a call or a branch of #if, is between CS_SCANNER_PART_OPEN and CS_SCANNER_PART_CLOSE. */
#define CS_SCANNER_PART_NAME '\n'
#define CS_SCANNER_PART_OPEN '\x01'
#define CS_SCANNER_PART_CLOSE '\x02'

/* The name of a string with a backslash, which is not worked out: no macro can have it. */
#define CS_SCANNER_PART_ESCAPED '\\'

/* A function declared or defined outside of any class and of any function body. In a namespace, only those whose symbol does not
 * depend on it are noted, as the others are different functions. */
typedef struct {
    char* name;                /* the name that the program uses */
    char* label;               /* the parts of the symbol given by asm("symbol"), or NULL without any */
    cs_function_macro_t macro; /* the macro that it is written with */
    size_t start;              /* the first word of the declaration */
    size_t end;                /* the sign that ends it: a semicolon, a brace, a comma */
    bool is_defined;
    bool is_static;
    bool is_inline;
    bool is_extern;
    bool is_extern_c; /* extern "C", alone or by a block */
    bool is_unsure;   /* a word that is not of the language, maybe a macro, may change its name */
    bool has_attribute;
    size_t depth; /* the number of #if open there */
    bool is_in_namespace;
} cs_scanned_function_t;

/* A comment that starts a section. */
typedef struct {
    cs_section_t section;
    size_t start;
    size_t end;
} cs_marker_t;

/* A line of the preprocessor. */
typedef struct {
    char* keyword;
    char* argument;
    size_t start;
    size_t end;
    size_t depth;    /* the number of #if open after it */
    bool is_skipped; /* in #if 0 */
} cs_directive_t;

/* The start of a line where something can be added: not in a comment, a declaration, a body, a class or a namespace. */
typedef struct {
    size_t offset;
    size_t depth; /* the number of #if open there */
} cs_free_line_t;

/* What a text in C or C++ contains. Offsets are from the start of the text. */
typedef struct {
    cs_scanned_function_t* functions;
    size_t function_count;
    char** hidden_names; /* the functions defined in a namespace that are not noted */
    size_t hidden_count;
    char** names; /* every word used outside of parentheses and bodies: the variables are among them */
    size_t name_count;
    size_t* item_ends; /* the end of each declaration and definition */
    size_t item_count;
    cs_marker_t* markers;
    size_t marker_count;
    cs_directive_t* directives;
    size_t directive_count;
    cs_free_line_t* free_lines;
    size_t free_line_count;
    size_t first_code;   /* the first word that is neither a comment nor for the preprocessor */
    size_t last_code;    /* the end of the last one */
    const char* problem; /* why nothing can be added safely, or NULL */
    size_t problem_line;
} cs_scan_t;

/**
 * Find what a text in C or C++ contains, without compiling it: macros are not replaced, and the conditions of the
 * preprocessor are not evaluated, except #if 0.
 * @param text The text, which ends with a NUL character.
 * @return What it contains, to free with csg_scanner_free_scan.
 */
cs_scan_t csg_scanner_scan_text(const char* text);

/**
 * Join the parts of the value of a macro, as the compiler does. The prefixes of corstate.h are known, and the other names are kept.
 * @param text The value.
 * @return The parts joined, to free, or NULL when the value has something else than strings and names.
 */
char* csg_scanner_join_parts(const char* text);

/**
 * Free a scan.
 * @param scan The scan.
 */
void csg_scanner_free_scan(cs_scan_t* scan);

#endif /* CS_SCANNER_H */
