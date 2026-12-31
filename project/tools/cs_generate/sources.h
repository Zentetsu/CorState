/*
 * File: sources.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#ifndef SOURCES_H
#define SOURCES_H

#include "machineFile.h"
#include "scanner.h"
#include "textFile.h"
#include "util.h"

/* The place of the two files of the key "path". Those of the key "sources" come after them. */
enum { HEADER, SOURCE, FILE_COUNT };

/* The system that the code is for. Only a label written by hand depends on it (B13). */
typedef enum System { SYSTEM_LINUX, SYSTEM_MACOS } System;

/* What a file has to do with the header of the library. */
typedef struct LibraryUse {
    bool m_isUsing;        /* macros are added to the file */
    bool m_hasLibrary;     /* it includes the header, by itself or by another file that was read */
    bool m_isIncludeAdded; /* it must be given the #include */
} LibraryUse;

/* The files of a machine, and what they contain. */
typedef struct Sources {
    const MachineFile* m_machine;
    System m_system;
    size_t m_fileCount;
    TextFile* m_files;
    Scan* m_scans;
    LibraryUse* m_uses;
    bool m_isIncluding; /* the source includes the header */
} Sources;

/* How the files write a function that the machine names. */
typedef enum FunctionForm {
    FORM_NONE,         /* they do not */
    FORM_RIGHT,        /* with its macro, or by hand with the same symbol */
    FORM_OLD,          /* under its plain name only, as before the macros */
    FORM_OTHER_SYSTEM, /* with the label that gives this symbol on the other system */
    FORM_OTHER_KIND    /* with the macro of the other kind */
} FunctionForm;

/* What a file has about one function: all its declarations and definitions together. */
typedef struct Presence {
    bool m_isPresent;
    bool m_isDefined;
    bool m_hasSymbol;     /* what this file has is enough to give the right symbol */
    bool m_hasOtherLabel; /* it has the label of the other system */
    bool m_isStatic;
    bool m_isInline;
    bool m_isExternal; /* declared once at least without inline, or with extern: C then creates it */
    bool m_isExternC;
    bool m_isInNamespace;
    bool m_isUnsure; /* a macro or a condition may change what is known */
    bool m_hasAttribute;
} Presence;

/* What is known of a function that the machine names. */
typedef struct FunctionState {
    FunctionForm m_form;
    Presence m_header;           /* what the headers have, all together */
    Presence m_source;           /* what one source has: the one where the function is right, or else where it is defined */
    size_t m_unit;               /* this source */
    size_t m_place;              /* the file to name to the user */
    bool m_isPlain;              /* the program calls it by the name that the machine gives */
    bool m_isDeclarationMissing; /* one can be added to the header */
    bool m_isDefinitionMissing;  /* one can be added to the source */
} FunctionState;

/**
 * Make room for the files of a machine, which are not read yet.
 * @param sources The sources to fill.
 * @param machine The machine.
 * @param system The system that the code is for.
 */
void openSources(Sources* sources, const MachineFile* machine, System system);

/**
 * Read the files of a machine. A header to complete that does not exist, or that is empty, is given a guard. A file of the key
 * "sources" must exist.
 * @param sources The sources to fill.
 * @param machine The machine.
 * @param system The system that the code is for.
 * @return Whether they can be used; if not, a message was printed.
 */
bool readSources(Sources* sources, const MachineFile* machine, System system);

/**
 * Find what a text contains, in the place of one of the files.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it can be read safely; if not, a message was printed.
 */
bool scanSource(Sources* sources, size_t file);

/**
 * Take the new contents as the contents, and find what they contain.
 * @param sources The sources.
 * @return Whether they can be read safely; if not, a message was printed.
 */
bool refreshSources(Sources* sources);

/**
 * Free the files.
 * @param sources The sources.
 */
void freeSources(Sources* sources);

/**
 * Check whether a file includes another one. The folders are not compared.
 * @param scan What the file contains.
 * @param name The name of the other file, without folder.
 * @return Whether it does.
 */
bool hasInclude(const Scan* scan, const char* name);

/**
 * Check whether a name is already used in one of the files, outside of any function, for a variable for example, or by a macro.
 * @param sources The sources.
 * @param name The name.
 * @return Whether it is.
 */
bool hasName(const Sources* sources, const char* name);

/**
 * Find which files must be given the #include of the library, to use its macros. A file has it when it includes another one that
 * has it, so the headers are given it first.
 * @param sources The sources, where m_isUsing is set for each file.
 */
void findMissingIncludes(Sources* sources);

/**
 * Check whether a declaration gives a function the symbol that the library looks for (B13), on the system that the code is for. A label
 * in several parts is judged once joined, and one value of its macros that makes it right is enough.
 * @param sources The sources.
 * @param file The place of the file of the declaration, whose language counts.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
bool hasSymbol(const Sources* sources, size_t file, const ScannedFunction* scanned, const FunctionName* function);

/**
 * Check whether a declaration has the label of a function of before the macros: its plain name, or on macOS also its plain name after an
 * underscore. The function _move with the label "_move" is the old form of _move, and not of move.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
bool hasOldLabel(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function);

/**
 * Find what the files have about a function, and what they miss: a declaration in the header, a definition in the
 * source. A function that a file of the key "sources" has is there. A function that is there but not found is left to the user: another one would contradict it.
 * When the program has several names for the same symbol, one that is right is enough.
 * @param sources The sources.
 * @param function The function.
 * @return What is known.
 */
FunctionState getState(const Sources* sources, const FunctionName* function);

/**
 * Tell why csLoadJSONFile would not find a function. Only what the files make certain is told: not what a macro, a
 * condition or an attribute may change.
 * @param sources The sources.
 * @param state What is known of the function.
 * @return The reason, one of those of the help, or NULL.
 */
const char* getReason(const Sources* sources, const FunctionState* state);

/**
 * Check whether a declaration of a function, in any file, has the label of the other system: the conversion leaves such a function alone.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @return Whether one does.
 */
bool isForOtherSystem(const Sources* sources, const FunctionName* function);

/**
 * Tell on the error output which functions csLoadJSONFile would still not find.
 * @param sources The sources.
 * @return EXIT_DONE when there is none, or EXIT_NOT_FOUND.
 */
ExitCode reportRemaining(const Sources* sources);

/**
 * Get the path to name to the user with a reason: only when it is a file of the key "sources".
 * @param sources The sources.
 * @param state What is known of the function.
 * @return The path, or NULL.
 */
const char* getListedPlace(const Sources* sources, const FunctionState* state);

#endif /* SOURCES_H */
