/*
 * File: sources.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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
#include "paths.h"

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

/**
 * Check whether a file is a header.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it is.
 */
static bool isHeaderFile(const Sources* sources, size_t file) { return hasCodeExtension(sources->m_files[file].m_path, true); }

/**
 * Check whether a file is compiled as C++. A header .h is compiled as the source of the machine.
 * @param sources The sources.
 * @param file The place of the file.
 * @return Whether it is.
 */
static bool isCompiledAsCpp(const Sources* sources, size_t file) {
    bool isListedCpp = file >= FILE_COUNT && isCppPath(sources->m_files[file].m_path);

    return isListedCpp || (sources->m_machine->m_isSourceCpp && (file < FILE_COUNT || isHeaderFile(sources, file)));
}

bool scanSource(Sources* sources, size_t file) {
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

void openSources(Sources* sources, const MachineFile* machine) {
    memset(sources, 0, sizeof(*sources));
    sources->m_machine = machine;

    for (size_t file = 0; file < FILE_COUNT + machine->m_listedCount; file++) {
        sources->m_files = (TextFile*)growArray(sources->m_files, file, sizeof(TextFile));
        sources->m_scans = (Scan*)growArray(sources->m_scans, file, sizeof(Scan));
        sources->m_uses = (LibraryUse*)growArray(sources->m_uses, file, sizeof(LibraryUse));
        memset(&sources->m_files[file], 0, sizeof(TextFile));
        memset(&sources->m_scans[file], 0, sizeof(Scan));
        memset(&sources->m_uses[file], 0, sizeof(LibraryUse));
        sources->m_files[file].m_path = file >= FILE_COUNT ? machine->m_listedPaths[file - FILE_COUNT] : machine->m_headerPath;
        sources->m_fileCount++;
    }

    sources->m_files[SOURCE].m_path = machine->m_sourcePath;
}

bool readSources(Sources* sources, const MachineFile* machine) {
    bool isRight = true;

    openSources(sources, machine);

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        if (!readTextFile(&sources->m_files[file])) {
            return false;
        }

        if (file < FILE_COUNT) {
            startFile(&sources->m_files[file], file == HEADER);
        } else if (!sources->m_files[file].m_exists) {
            printMessage("%s does not exist, and SM.sources lists it", sources->m_files[file].m_path);
            return false;
        }

        isRight = scanSource(sources, file) && isRight;
    }

    return isRight;
}

bool refreshSources(Sources* sources) {
    bool isRight = true;

    for (size_t file = 0; file < sources->m_fileCount; file++) {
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
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        freeTextFile(&sources->m_files[file]);
        freeScan(&sources->m_scans[file]);
    }

    free(sources->m_files);
    free(sources->m_scans);
    free(sources->m_uses);
    memset(sources, 0, sizeof(*sources));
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

/**
 * Check whether a line of the preprocessor defines a macro.
 * @param directive The line.
 * @param name The name of the macro.
 * @return Whether it does.
 */
static bool isDefining(const Directive* directive, const char* name) {
    size_t length = strlen(name);

    return strcmp(directive->m_keyword, "define") == 0 && strcspn(directive->m_argument, " \t(/") == length && strncmp(directive->m_argument, name, length) == 0;
}

bool hasName(const Sources* sources, const char* name) {
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        const Scan* scan = &sources->m_scans[file];

        for (size_t i = 0; i < scan->m_nameCount; i++) {
            if (strcmp(scan->m_names[i], name) == 0) {
                return true;
            }
        }
        for (size_t i = 0; i < scan->m_directiveCount; i++) {
            if (isDefining(&scan->m_directives[i], name)) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Check whether a file includes another one of those that were read.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the other one.
 * @return Whether it does.
 */
static bool isIncluding(const Sources* sources, size_t file, size_t other) {
    if (file == SOURCE && other == HEADER) {
        return sources->m_isIncluding;
    }

    return hasInclude(&sources->m_scans[file], getFileName(sources->m_files[other].m_path));
}

/**
 * Find the files that have the header of the library because they include one that has it.
 * @param sources The sources, where m_hasLibrary is completed.
 */
static void spreadLibrary(Sources* sources) {
    bool isChanged = true;

    while (isChanged) {
        isChanged = false;

        for (size_t file = 0; file < sources->m_fileCount; file++) {
            for (size_t other = 0; other < sources->m_fileCount && !sources->m_uses[file].m_hasLibrary; other++) {
                sources->m_uses[file].m_hasLibrary = other != file && sources->m_uses[other].m_hasLibrary && isIncluding(sources, file, other);
                isChanged = isChanged || sources->m_uses[file].m_hasLibrary;
            }
        }
    }
}

void findMissingIncludes(Sources* sources) {
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        sources->m_uses[file].m_hasLibrary = hasInclude(&sources->m_scans[file], "corstate.h");
        sources->m_uses[file].m_isIncludeAdded = false;
    }

    for (int isSource = 0; isSource <= 1; isSource++) {
        for (size_t file = 0; file < sources->m_fileCount; file++) {
            LibraryUse* use = &sources->m_uses[file];
            spreadLibrary(sources);

            if (use->m_isUsing && !use->m_hasLibrary && isHeaderFile(sources, file) == (isSource == 0)) {
                use->m_isIncludeAdded = true;
                use->m_hasLibrary = true;
            }
        }
    }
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

bool hasSymbol(const Sources* sources, size_t file, const ScannedFunction* scanned, const FunctionName* function) {
    if (scanned->m_macro != MACRO_NONE) {
        return (scanned->m_macro == MACRO_ACTION) == function->m_isAction && strcmp(scanned->m_name, function->m_name) == 0;
    }

    if (scanned->m_label != NULL) {
        return isSymbol(scanned->m_label, function);
    }

    return isSymbol(scanned->m_name, function) && (scanned->m_isExternC || !isCompiledAsCpp(sources, file));
}

/**
 * Find how the files write a function.
 * @param sources The sources.
 * @param function The function.
 * @param name Receives the name that the program uses, unchanged for FORM_NONE.
 * @param place Receives the place of a file that has this form, unchanged for FORM_NONE.
 * @return The form. The right one wins, since the others then have another reason to be there.
 */
static FunctionForm findForm(const Sources* sources, const FunctionName* function, const char** name, size_t* place) {
    FunctionForm form = FORM_NONE;

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_functionCount; i++) {
            const ScannedFunction* scanned = &sources->m_scans[file].m_functions[i];
            bool isNamed = strcmp(scanned->m_name, function->m_name) == 0;

            if (hasSymbol(sources, file, scanned, function) || (scanned->m_label == NULL && isSymbol(scanned->m_name, function))) {
                *name = scanned->m_name;
                *place = file;
                return FORM_RIGHT;
            }

            if (isNamed && scanned->m_macro != MACRO_NONE && form != FORM_OTHER_KIND) {
                form = FORM_OTHER_KIND;
                *place = file;
            } else if (form == FORM_NONE && (isNamed || (scanned->m_label != NULL && strcmp(scanned->m_label, function->m_name) == 0))) {
                form = FORM_OLD;
                *place = file;
            }
        }
    }

    return form;
}

/**
 * Find what a file has about a function.
 * @param sources The sources.
 * @param file The place of the file.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @return What it has.
 */
static Presence findPresence(const Sources* sources, size_t file, const FunctionName* function, const char* name) {
    const Scan* scan = &sources->m_scans[file];
    size_t depth = findRegion(scan, sources->m_files[file].m_size).m_depth;
    Presence presence;

    memset(&presence, 0, sizeof(presence));

    for (size_t i = 0; i < scan->m_functionCount; i++) {
        const ScannedFunction* scanned = &scan->m_functions[i];

        if (strcmp(scanned->m_name, name) == 0) {
            presence.m_isPresent = true;
            presence.m_isDefined = presence.m_isDefined || scanned->m_isDefined;
            presence.m_hasSymbol = presence.m_hasSymbol || hasSymbol(sources, file, scanned, function);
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

/**
 * Find what all the headers have about a function.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param place Receives the place of the first header that has it, unchanged when there is none.
 * @return What they have.
 */
static Presence findHeaderPresence(const Sources* sources, const FunctionName* function, const char* name, size_t* place) {
    Presence all = findPresence(sources, HEADER, function, name);
    *place = all.m_isPresent ? HEADER : *place;

    for (size_t file = FILE_COUNT; file < sources->m_fileCount; file++) {
        Presence one = findPresence(sources, file, function, name);

        if (one.m_isPresent && isHeaderFile(sources, file)) {
            *place = all.m_isPresent ? *place : file;
            all.m_isPresent = true;
            all.m_isDefined = all.m_isDefined || one.m_isDefined;
            all.m_hasSymbol = all.m_hasSymbol || one.m_hasSymbol;
            all.m_isStatic = all.m_isStatic || one.m_isStatic;
            all.m_isInline = all.m_isInline || one.m_isInline;
            all.m_isExternal = all.m_isExternal || one.m_isExternal;
            all.m_isExternC = all.m_isExternC || one.m_isExternC;
            all.m_isInNamespace = all.m_isInNamespace || one.m_isInNamespace;
            all.m_isUnsure = all.m_isUnsure || one.m_isUnsure;
            all.m_hasAttribute = all.m_hasAttribute || one.m_hasAttribute;
        }
    }

    return all;
}

/**
 * Choose the source that decides for a function: one where it is right, or else one that defines it, or else one that declares it,
 * or else the source of the machine.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param state What is known of the function, completed.
 */
static void chooseUnit(const Sources* sources, const FunctionName* function, const char* name, FunctionState* state) {
    FunctionState best = *state;
    int bestScore = -1;

    for (size_t file = SOURCE; file < sources->m_fileCount; file++) {
        if (isHeaderFile(sources, file)) {
            continue;
        }

        state->m_unit = file;
        state->m_source = findPresence(sources, file, function, name);
        int score = (state->m_source.m_isPresent ? 1 : 0) + (state->m_source.m_isDefined ? 1 : 0);
        score += score == 2 && getReason(sources, state) == NULL ? 1 : 0;

        if (score > bestScore) {
            best = *state;
            bestScore = score;
        }
    }

    *state = best;
}

FunctionState getState(const Sources* sources, const FunctionName* function) {
    const char* name = function->m_name;
    size_t formPlace = SOURCE;
    FunctionState state;

    memset(&state, 0, sizeof(state));
    state.m_form = findForm(sources, function, &name, &formPlace);
    state.m_isPlain = strcmp(name, function->m_name) == 0;
    state.m_place = SOURCE;
    state.m_header = findHeaderPresence(sources, function, name, &state.m_place);
    chooseUnit(sources, function, name, &state);

    const Presence* header = &state.m_header;
    const Presence* source = &state.m_source;
    bool isLocal = header->m_isStatic || source->m_isStatic || header->m_isInline || source->m_isInline;
    bool isSpecial = isLocal || header->m_isInNamespace || source->m_isInNamespace || !state.m_isPlain;
    bool isKnown = state.m_form == FORM_OLD || state.m_form == FORM_OTHER_KIND;

    state.m_place = source->m_isPresent ? state.m_unit : state.m_place;
    state.m_place = isKnown ? formPlace : state.m_place;
    state.m_isDeclarationMissing = !isKnown && !header->m_isPresent && !isSpecial && !source->m_isExternC && state.m_unit == SOURCE;
    state.m_isDefinitionMissing = !isKnown && !source->m_isPresent && !header->m_isDefined && !isSpecial;

    return state;
}

/**
 * Check whether a source may include the headers: directly, or by any other header, which is not read.
 * @param sources The sources.
 * @param file The place of the source.
 * @return Whether it contains one #include at least.
 */
static bool mayIncludeHeader(const Sources* sources, size_t file) {
    const Scan* scan = &sources->m_scans[file];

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
    bool isExternal = !isCompiledAsCpp(sources, state->m_unit) && (header->m_isExternal || source->m_isExternal);
    bool isFound = source->m_isDefined ? source->m_hasSymbol || (header->m_hasSymbol && mayIncludeHeader(sources, state->m_unit)) : header->m_hasSymbol;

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

const char* getListedPlace(const Sources* sources, const FunctionState* state) {
    bool isListed = state->m_place >= FILE_COUNT && !state->m_isDefinitionMissing;

    return isListed ? sources->m_files[state->m_place].m_path : NULL;
}

ExitCode reportRemaining(const Sources* sources) {
    const MachineFile* machine = sources->m_machine;
    ExitCode code = EXIT_DONE;

    for (size_t i = 0; i < machine->m_functionCount; i++) {
        FunctionState state = getState(sources, &machine->m_functions[i]);
        const char* reason = getReason(sources, &state);

        if (reason != NULL) {
            const char* listed = getListedPlace(sources, &state);
            printMessage("%s is left to you, and the machine will not load: %s%s%s%s", machine->m_functions[i].m_name, reason, listed != NULL ? " in " : "", listed != NULL ? listed : "",
                         strcmp(reason, "old form") == 0 ? ", see --convert" : "");
            code = EXIT_NOT_FOUND;
        }
    }

    return code;
}
