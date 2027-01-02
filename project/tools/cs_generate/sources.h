/*
 * File: sources.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Sat Jan 02 2027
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
 * the Free Software Foundation, version 3.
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

#ifndef CS_SOURCES_H
#define CS_SOURCES_H

#include "machine_file.h"
#include "scanner.h"
#include "text_file.h"
#include "util.h"

/* The place of the two files of the key "path". Those of the key "sources" come after them. */
enum { HEADER, SOURCE, FILE_COUNT };

/* The system that the code is for. Only a label written by hand depends on it (B13). */
typedef enum { SYSTEM_LINUX, SYSTEM_MACOS } cs_system_t;

/* What a file has to do with the header of the library. */
typedef struct {
    bool is_using;         /* macros are added to the file */
    bool has_library;      /* it includes the header, by itself or by another file that was read */
    bool is_include_added; /* it must be given the #include */
} cs_library_use_t;

/* The files of a machine, and what they contain. */
typedef struct {
    const cs_machine_file_t* machine;
    cs_system_t system;
    size_t file_count;
    cs_text_file_t* files;
    cs_scan_t* scans;
    cs_library_use_t* uses;
    bool is_including; /* the source includes the header */
} cs_sources_t;

/* How the files write a function that the machine names. */
typedef enum {
    FORM_NONE,         /* they do not */
    FORM_RIGHT,        /* with its macro, or by hand with the same symbol */
    FORM_OLD,          /* under its plain name only, as before the macros */
    FORM_OTHER_SYSTEM, /* with the label that gives this symbol on the other system */
    FORM_OTHER_NAME,   /* under the name of the symbol, by hand, with a label that gives another one */
    FORM_OTHER_KIND    /* with the macro of the other kind */
} cs_function_form_t;

/* What a file has about one function: all its declarations and definitions together. */
typedef struct {
    bool is_present;
    bool is_defined;
    bool has_symbol;      /* what this file has is enough to give the right symbol */
    bool has_other_label; /* it has the label of the other system */
    bool has_other_name;  /* it has the name of the symbol, with a label that gives another one */
    bool is_static;
    bool is_inline;
    bool is_external; /* declared once at least without inline, or with extern: C then creates it */
    bool is_extern_c;
    bool is_in_namespace;
    bool is_unsure; /* a macro or a condition may change what is known */
    bool has_attribute;
} cs_presence_t;

/* What is known of a function that the machine names. */
typedef struct {
    cs_function_form_t form;
    cs_presence_t header;        /* what the headers have, all together */
    cs_presence_t source;        /* what one source has: the one where the function is right, or else where it is defined */
    size_t unit;                 /* this source */
    size_t place;                /* the file to name to the user */
    bool is_plain;               /* the program calls it by the name that the machine gives */
    bool is_declaration_missing; /* one can be added to the header */
    bool is_definition_missing;  /* one can be added to the source */
} cs_function_state_t;

/**
 * Make room for the files of a machine, which are not read yet.
 * @param sources The sources to fill.
 * @param machine The machine.
 * @param system The system that the code is for.
 */
void csg_sources_open(cs_sources_t* sources, const cs_machine_file_t* machine, cs_system_t system);

/**
 * Read the files of a machine. A header to complete that does not exist, or that is empty, is given a guard. A file of the key
 * "sources" must exist.
 * @param sources The sources to fill.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @return Whether they can be used; if not, a message was printed.
 */
bool csg_sources_read(cs_sources_t* sources, const cs_machine_file_t* machine, cs_system_t system);

/**
 * Find what a text contains, in the place of one of the files.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it can be read safely; if not, a message was printed.
 */
bool csg_sources_scan_source(cs_sources_t* sources, size_t file);

/**
 * Take the new contents as the contents, and find what they contain.
 * @param sources The sources.
 * @return Whether they can be read safely; if not, a message was printed.
 */
bool csg_sources_refresh(cs_sources_t* sources);

/**
 * Free the files.
 * @param sources The sources.
 */
void csg_sources_free(cs_sources_t* sources);

/**
 * Check whether a file includes another one. The folders are not compared.
 * @param scan What the file contains.
 * @param name The name of the other file, without folder.
 * @return Whether it does.
 */
bool csg_sources_has_include(const cs_scan_t* scan, const char* name);

/**
 * Check whether a name is already used in one of the files, outside of any function, for a variable for example, or by a macro.
 * @param sources The sources.
 * @param name The name.
 * @return Whether it is.
 */
bool csg_sources_has_name(const cs_sources_t* sources, const char* name);

/**
 * Find which files must be given the #include of the library, to use its macros. A file has it when it includes another one that
 * has it, so the headers are given it first.
 * @param sources The sources, where is_using is set for each file.
 */
void csg_sources_find_missing_includes(cs_sources_t* sources);

/**
 * Check whether a declaration gives a function the symbol that the library looks for (B13), on the system that the code is for. A label
 * in several parts is judged once joined, and one value of its macros that makes it right is enough.
 * @param sources The sources.
 * @param file The place of the file of the declaration, whose language counts.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
bool csg_sources_has_symbol(const cs_sources_t* sources, size_t file, const cs_scanned_function_t* scanned, const cs_function_name_t* function);

/**
 * Check whether a declaration has the label of a function of before the macros: its plain name, or on macOS also its plain name after an
 * underscore. The function _move with the label "_move" is the old form of _move, and not of move.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
bool csg_sources_has_old_label(const cs_sources_t* sources, const cs_scanned_function_t* scanned, const cs_function_name_t* function);

/**
 * Find what the files have about a function, and what they miss: a declaration in the header, a definition in the
 * source. A function that a file of the key "sources" has is there. A function that is there but not found is left to the user: another one would contradict it.
 * When the program has several names for the same symbol, one that is right is enough.
 * @param sources The sources.
 * @param function The function.
 * @return What is known.
 */
cs_function_state_t csg_sources_get_state(const cs_sources_t* sources, const cs_function_name_t* function);

/**
 * Tell why cs_load_json_file would not find a function. Only what the files make certain is told: not what a macro, a
 * condition or an attribute may change.
 * @param sources The sources.
 * @param state What is known of the function.
 * @return The reason, one of those of the help, or NULL.
 */
const char* csg_sources_get_reason(const cs_sources_t* sources, const cs_function_state_t* state);

/**
 * Check whether a declaration of a function, in any file, has the label of the other system or of another name: the conversion leaves such a
 * function alone.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @return Whether one does.
 */
bool csg_sources_has_wrong_label(const cs_sources_t* sources, const cs_function_name_t* function);

/**
 * Tell on the error output which functions cs_load_json_file would still not find.
 * @param sources The sources.
 * @return EXIT_DONE when there is none, or EXIT_NOT_FOUND.
 */
cs_exit_code_t csg_sources_report_remaining(const cs_sources_t* sources);

/**
 * Get the path to name to the user with a reason: only when it is a file of the key "sources".
 * @param sources The sources.
 * @param state What is known of the function.
 * @return The path, or NULL.
 */
const char* csg_sources_get_listed_place(const cs_sources_t* sources, const cs_function_state_t* state);

#endif /* CS_SOURCES_H */
