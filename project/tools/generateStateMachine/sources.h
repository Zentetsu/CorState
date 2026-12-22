/*
 * File: sources.h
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

#ifndef SOURCES_H
#define SOURCES_H

#include "machineFile.h"
#include "scanner.h"
#include "textFile.h"
#include "util.h"

enum { HEADER, SOURCE, FILE_COUNT };

/* The header and the source of a machine, and what they contain. */
typedef struct Sources {
    const MachineFile* m_machine;
    TextFile m_files[FILE_COUNT];
    Scan m_scans[FILE_COUNT];
    bool m_isIncluding; /* the source includes the header */
} Sources;

/* How the two files write a function that the machine names. */
typedef enum FunctionForm {
    FORM_NONE,      /* they do not */
    FORM_RIGHT,     /* with its macro, or by hand with the same symbol */
    FORM_OLD,       /* under its plain name only, as before the macros */
    FORM_OTHER_KIND /* with the macro of the other kind */
} FunctionForm;

/* What a file has about one function: all its declarations and definitions together. */
typedef struct Presence {
    bool m_isPresent;
    bool m_isDefined;
    bool m_hasSymbol; /* what this file has is enough to give the right symbol */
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
    Presence m_header;
    Presence m_source;
    bool m_isPlain;              /* the program calls it by the name that the machine gives */
    bool m_isDeclarationMissing; /* one can be added to the header */
    bool m_isDefinitionMissing;  /* one can be added to the source */
} FunctionState;

/**
 * Read the two files of a machine. A header that does not exist, or that is empty, is given a guard.
 * @param sources The sources to fill.
 * @param machine The machine.
 * @return Whether they can be used; if not, a message was printed.
 */
bool readSources(Sources* sources, const MachineFile* machine);

/**
 * Find what a text contains, in the place of one of the two files.
 * @param sources The sources.
 * @param file HEADER or SOURCE.
 * @return Whether it can be read safely; if not, a message was printed.
 */
bool scanSource(Sources* sources, int file);

/**
 * Take the new contents as the contents, and find what they contain.
 * @param sources The sources.
 * @return Whether they can be read safely; if not, a message was printed.
 */
bool refreshSources(Sources* sources);

/**
 * Free the two files.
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
 * Find which files must include the header of the library, to use its macros. The source has it by the header of the machine.
 * @param sources The sources.
 * @param isUsing For HEADER and SOURCE, whether macros are added to this file.
 * @param isNeeded Receives, for each, whether the #include must be added.
 */
void findMissingIncludes(const Sources* sources, const bool* isUsing, bool* isNeeded);

/**
 * Check whether a declaration gives a function the symbol that the library looks for (B13).
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
bool hasSymbol(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function);

/**
 * Find what the two files have about a function, and what they miss: a declaration in the header, a definition in the
 * source. A function that is there but not found is left to the user: another one would contradict it.
 * @param sources The sources.
 * @param function The function.
 * @return What is known.
 */
FunctionState getState(const Sources* sources, const FunctionName* function);

/**
 * Tell why csLoadJSONFile would not find a function. Only what the two files make certain is told: not what a macro, a
 * condition or an attribute may change.
 * @param sources The sources.
 * @param state What is known of the function.
 * @return The reason, one of those of the help, or NULL.
 */
const char* getReason(const Sources* sources, const FunctionState* state);

/**
 * Tell on the error output which functions csLoadJSONFile would still not find.
 * @param sources The sources.
 * @return EXIT_DONE when there is none, or EXIT_NOT_FOUND.
 */
ExitCode reportRemaining(const Sources* sources);

#endif /* SOURCES_H */
