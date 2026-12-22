/*
 * File: sources.c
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

#include "sources.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "completion.h"
#include "corstate/corstate.h"

/**
 * Get the name of the guard of a header: STATEMACHINE_HPP for StateMachine.hpp.
 * @param path The path to the header.
 * @return The name, to free.
 */
static char* getGuard(const char* path) {
    const char* name = getFileName(path);
    char* guard = formatText("%s%s", isdigit((unsigned char)*name) ? "SM_" : "", name);

    for (char* character = guard; *character != '\0'; character++) {
        *character = isalnum((unsigned char)*character) ? (char)toupper((unsigned char)*character) : '_';
    }

    return guard;
}

/**
 * Give a file that does not exist, or that is empty, the text to complete: the guard of a header, or nothing for a source.
 * @param file The file.
 * @param isHeader Whether it is the header.
 */
static void startFile(TextFile* file, bool isHeader) {
    if (file->m_size > 0 || !isHeader) {
        return;
    }

    char* guard = getGuard(file->m_path);

    free(file->m_text);
    file->m_text = formatText("#ifndef %s\n#define %s\n\n#endif\n", guard, guard);
    file->m_size = strlen(file->m_text);
    free(guard);
}

bool scanSource(Sources* sources, int file) {
    const char* path = sources->m_files[file].m_path;
    Scan* scan = &sources->m_scans[file];

    *scan = scanText(sources->m_files[file].m_text);

    if (scan->m_problem != NULL) {
        printMessage("%s:%zu: %s, so it cannot be read safely", path, scan->m_problemLine, scan->m_problem);
    }

    if (file == SOURCE) {
        sources->m_isIncluding = hasInclude(scan, getFileName(sources->m_files[HEADER].m_path));
    }

    return scan->m_problem == NULL;
}

bool readSources(Sources* sources, const MachineFile* machine) {
    bool isRight = true;

    memset(sources, 0, sizeof(*sources));
    sources->m_machine = machine;
    sources->m_files[HEADER].m_path = machine->m_headerPath;
    sources->m_files[SOURCE].m_path = machine->m_sourcePath;

    for (int file = 0; file < FILE_COUNT; file++) {
        if (!readTextFile(&sources->m_files[file])) {
            return false;
        }

        startFile(&sources->m_files[file], file == HEADER);
        isRight = scanSource(sources, file) && isRight;
    }

    return isRight;
}

bool refreshSources(Sources* sources) {
    bool isRight = true;

    for (int file = 0; file < FILE_COUNT; file++) {
        TextFile* text = &sources->m_files[file];

        if (text->m_newText != NULL) {
            free(text->m_text);
            text->m_text = text->m_newText;
            text->m_size = text->m_newSize;
            text->m_newText = NULL;
            freeScan(&sources->m_scans[file]);
            isRight = scanSource(sources, file) && isRight;
        }
    }

    return isRight;
}

void freeSources(Sources* sources) {
    for (int file = 0; file < FILE_COUNT; file++) {
        freeTextFile(&sources->m_files[file]);
        freeScan(&sources->m_scans[file]);
    }
}

bool hasInclude(const Scan* scan, const char* name) {
    size_t length = strlen(name);

    for (size_t i = 0; i < scan->m_directiveCount; i++) {
        const char* argument = scan->m_directives[i].m_argument;
        const char* found = strcmp(scan->m_directives[i].m_keyword, "include") == 0 ? strstr(argument, name) : NULL;

        if (found != NULL && found > argument && strchr("/<\"", found[-1]) != NULL && found[length] != '\0' && strchr(">\"", found[length]) != NULL) {
            return true;
        }
    }

    return false;
}

void findMissingIncludes(const Sources* sources, const bool* isUsing, bool* isNeeded) {
    bool isInHeader = hasInclude(&sources->m_scans[HEADER], "corstate.h");
    bool isInSource = hasInclude(&sources->m_scans[SOURCE], "corstate.h");

    isNeeded[HEADER] = isUsing[HEADER] && !isInHeader;
    isNeeded[SOURCE] = isUsing[SOURCE] && !isInSource && !(sources->m_isIncluding && (isInHeader || isNeeded[HEADER]));
}

/**
 * Check whether a word is the symbol that the library looks for.
 * @param word The word.
 * @param function The function that the machine names.
 * @return Whether it is.
 */
static bool isSymbol(const char* word, const FunctionName* function) {
    const char* prefix = function->m_isAction ? CS_ACTION_PREFIX : CS_EVALUATION_PREFIX;

    return strncmp(word, prefix, strlen(prefix)) == 0 && strcmp(word + strlen(prefix), function->m_name) == 0;
}

bool hasSymbol(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function) {
    if (scanned->m_macro != MACRO_NONE) {
        return (scanned->m_macro == MACRO_ACTION) == function->m_isAction && strcmp(scanned->m_name, function->m_name) == 0;
    }

    if (scanned->m_label != NULL) {
        return isSymbol(scanned->m_label, function);
    }

    return isSymbol(scanned->m_name, function) && (scanned->m_isExternC || !sources->m_machine->m_isSourceCpp);
}

/**
 * Find how the two files write a function.
 * @param sources The sources.
 * @param function The function.
 * @param name Receives the name that the program uses, unchanged for FORM_NONE.
 * @return The form. The right one wins, since the others then have another reason to be there.
 */
static FunctionForm findForm(const Sources* sources, const FunctionName* function, const char** name) {
    FunctionForm form = FORM_NONE;

    for (int file = 0; file < FILE_COUNT; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_functionCount; i++) {
            const ScannedFunction* scanned = &sources->m_scans[file].m_functions[i];
            bool isNamed = strcmp(scanned->m_name, function->m_name) == 0;

            if (hasSymbol(sources, scanned, function) || (scanned->m_label == NULL && isSymbol(scanned->m_name, function))) {
                *name = scanned->m_name;
                return FORM_RIGHT;
            }

            if (isNamed && scanned->m_macro != MACRO_NONE) {
                form = FORM_OTHER_KIND;
            } else if (form == FORM_NONE && (isNamed || (scanned->m_label != NULL && strcmp(scanned->m_label, function->m_name) == 0))) {
                form = FORM_OLD;
            }
        }
    }

    return form;
}

/**
 * Find what a file has about a function.
 * @param sources The sources.
 * @param file HEADER or SOURCE.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @return What it has.
 */
static Presence findPresence(const Sources* sources, int file, const FunctionName* function, const char* name) {
    const Scan* scan = &sources->m_scans[file];
    size_t depth = findRegion(scan, sources->m_files[file].m_size).m_depth;
    Presence presence;

    memset(&presence, 0, sizeof(presence));

    for (size_t i = 0; i < scan->m_functionCount; i++) {
        const ScannedFunction* scanned = &scan->m_functions[i];

        if (strcmp(scanned->m_name, name) == 0) {
            presence.m_isPresent = true;
            presence.m_isDefined = presence.m_isDefined || scanned->m_isDefined;
            presence.m_hasSymbol = presence.m_hasSymbol || hasSymbol(sources, scanned, function);
            presence.m_isStatic = presence.m_isStatic || scanned->m_isStatic;
            presence.m_isInline = presence.m_isInline || scanned->m_isInline;
            presence.m_isExternal = presence.m_isExternal || !scanned->m_isInline || scanned->m_isExtern || scanned->m_macro != MACRO_NONE;
            presence.m_isExternC = presence.m_isExternC || scanned->m_isExternC;
            presence.m_isInNamespace = presence.m_isInNamespace || scanned->m_isInNamespace;
            presence.m_isUnsure = presence.m_isUnsure || scanned->m_isUnsure || scanned->m_depth != depth;
            presence.m_hasAttribute = presence.m_hasAttribute || scanned->m_hasAttribute;
        }
    }

    return presence;
}

FunctionState getState(const Sources* sources, const FunctionName* function) {
    const char* name = function->m_name;
    FunctionState state;

    memset(&state, 0, sizeof(state));
    state.m_form = findForm(sources, function, &name);
    state.m_isPlain = strcmp(name, function->m_name) == 0;
    state.m_header = findPresence(sources, HEADER, function, name);
    state.m_source = findPresence(sources, SOURCE, function, name);

    const Presence* header = &state.m_header;
    const Presence* source = &state.m_source;
    bool isLocal = header->m_isStatic || source->m_isStatic || header->m_isInline || source->m_isInline;
    bool isSpecial = isLocal || header->m_isInNamespace || source->m_isInNamespace || !state.m_isPlain;
    bool isKnown = state.m_form == FORM_OLD || state.m_form == FORM_OTHER_KIND;

    state.m_isDeclarationMissing = !isKnown && !header->m_isPresent && !isSpecial && !source->m_isExternC;
    state.m_isDefinitionMissing = !isKnown && !source->m_isPresent && !header->m_isDefined && !isSpecial;

    return state;
}

/**
 * Check whether a source may include the header: directly, or by any other header, which is not read.
 * @param sources The sources.
 * @return Whether it contains one #include at least.
 */
static bool mayIncludeHeader(const Sources* sources) {
    const Scan* scan = &sources->m_scans[SOURCE];

    for (size_t i = 0; i < scan->m_directiveCount; i++) {
        if (strncmp(scan->m_directives[i].m_keyword, "include", 7) == 0) {
            return true;
        }
    }

    return false;
}

const char* getReason(const Sources* sources, const FunctionState* state) {
    const Presence* header = &state->m_header;
    const Presence* source = &state->m_source;
    bool isSure = !header->m_isUnsure && !source->m_isUnsure;
    bool isInline = (header->m_isInline || source->m_isInline) && !header->m_hasAttribute && !source->m_hasAttribute;
    bool isExternal = !sources->m_machine->m_isSourceCpp && (header->m_isExternal || source->m_isExternal);
    bool isFound = source->m_isDefined ? source->m_hasSymbol || (header->m_hasSymbol && mayIncludeHeader(sources)) : header->m_hasSymbol;

    if (state->m_form == FORM_OLD) {
        return "old form";
    }
    if (state->m_form == FORM_OTHER_KIND) {
        return "wrong macro";
    }
    if (state->m_isDefinitionMissing) {
        return "missing";
    }
    if (!header->m_isDefined && !source->m_isDefined) {
        return header->m_isInNamespace || source->m_isInNamespace ? NULL : "declared but not defined";
    }
    if (isSure && (header->m_isStatic || source->m_isStatic)) {
        return "static";
    }
    if (isSure && isInline && !isExternal) {
        return "inline";
    }
    if (!isSure || isFound) {
        return NULL;
    }

    return state->m_isPlain ? "old form" : "needs extern \"C\" or an asm label";
}

ExitCode reportRemaining(const Sources* sources) {
    const MachineFile* machine = sources->m_machine;
    ExitCode code = EXIT_DONE;

    for (size_t i = 0; i < machine->m_functionCount; i++) {
        FunctionState state = getState(sources, &machine->m_functions[i]);
        const char* reason = getReason(sources, &state);

        if (reason != NULL) {
            printMessage("%s is left to you, and the machine will not load: %s%s", machine->m_functions[i].m_name, reason, strcmp(reason, "old form") == 0 ? ", see --convert" : "");
            code = EXIT_NOT_FOUND;
        }
    }

    return code;
}
