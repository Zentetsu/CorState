/*
 * File: scanner.h
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Fri Dec 25 2026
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

#ifndef SCANNER_H
#define SCANNER_H

#include <stdbool.h>
#include <stddef.h>

/* The parts of a header or of a source, each after a comment such as STATE DEFINITION. */
typedef enum Section { SECTION_VARIABLE, SECTION_STATE, SECTION_TRANSITION, SECTION_COUNT } Section;

/* The macros of corstate.h. */
typedef enum FunctionMacro { MACRO_NONE, MACRO_ACTION, MACRO_EVALUATION } FunctionMacro;

/* The parts of a label are joined in one text. A name that the preprocessor replaces is between two PART_NAME. What may be there or not, such as the
 * argument of a call or a branch of #if, is between PART_OPEN and PART_CLOSE. */
#define PART_NAME '\n'
#define PART_OPEN '\x01'
#define PART_CLOSE '\x02'

/* The name of a string with a backslash, which is not worked out: no macro can have it. */
#define PART_ESCAPED '\\'

/* A function declared or defined outside of any class and of any function body. In a namespace, only those whose symbol does not
 * depend on it are noted, as the others are different functions. */
typedef struct ScannedFunction {
    char* m_name;          /* the name that the program uses */
    char* m_label;         /* the parts of the symbol given by asm("symbol"), or NULL without any */
    FunctionMacro m_macro; /* the macro that it is written with */
    size_t m_start;        /* the first word of the declaration */
    size_t m_end;          /* the sign that ends it: a semicolon, a brace, a comma */
    bool m_isDefined;
    bool m_isStatic;
    bool m_isInline;
    bool m_isExtern;
    bool m_isExternC; /* extern "C", alone or by a block */
    bool m_isUnsure;  /* a word that is not of the language, maybe a macro, may change its name */
    bool m_hasAttribute;
    size_t m_depth; /* the number of #if open there */
    bool m_isInNamespace;
} ScannedFunction;

/* A comment that starts a section. */
typedef struct Marker {
    Section m_section;
    size_t m_start;
    size_t m_end;
} Marker;

/* A line of the preprocessor. */
typedef struct Directive {
    char* m_keyword;
    char* m_argument;
    size_t m_start;
    size_t m_end;
    size_t m_depth;   /* the number of #if open after it */
    bool m_isSkipped; /* in #if 0 */
} Directive;

/* The start of a line where something can be added: not in a comment, a declaration, a body, a class or a namespace. */
typedef struct FreeLine {
    size_t m_offset;
    size_t m_depth; /* the number of #if open there */
} FreeLine;

/* What a text in C or C++ contains. Offsets are from the start of the text. */
typedef struct Scan {
    ScannedFunction* m_functions;
    size_t m_functionCount;
    char** m_hiddenNames; /* the functions defined in a namespace that are not noted */
    size_t m_hiddenCount;
    char** m_names; /* every word used outside of parentheses and bodies: the variables are among them */
    size_t m_nameCount;
    size_t* m_itemEnds; /* the end of each declaration and definition */
    size_t m_itemCount;
    Marker* m_markers;
    size_t m_markerCount;
    Directive* m_directives;
    size_t m_directiveCount;
    FreeLine* m_freeLines;
    size_t m_freeLineCount;
    size_t m_firstCode;    /* the first word that is neither a comment nor for the preprocessor */
    size_t m_lastCode;     /* the end of the last one */
    const char* m_problem; /* why nothing can be added safely, or NULL */
    size_t m_problemLine;
} Scan;

/**
 * Find what a text in C or C++ contains, without compiling it: macros are not replaced, and the conditions of the
 * preprocessor are not evaluated, except #if 0.
 * @param text The text, which ends with a NUL character.
 * @return What it contains, to free with freeScan.
 */
Scan scanText(const char* text);

/**
 * Join the parts of the value of a macro, as the compiler does. The prefixes of corstate.h are known, and the other names are kept.
 * @param text The value.
 * @return The parts joined, to free, or NULL when the value has something else than strings and names.
 */
char* joinParts(const char* text);

/**
 * Free a scan.
 * @param scan The scan.
 */
void freeScan(Scan* scan);

#endif /* SCANNER_H */
