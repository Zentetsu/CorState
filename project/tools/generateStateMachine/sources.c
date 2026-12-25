/*
 * File: sources.c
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

#include "sources.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "completion.h"
#include "corstate/corstate.h"
#include "label.h"
#include "paths.h"

#define OLD_FORM "old form"
#define OTHER_SYSTEM "label of another system"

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

void openSources(Sources* sources, const MachineFile* machine, System system) {
    memset(sources, 0, sizeof(*sources));
    sources->m_system = system;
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

/**
 * Forget the labels of which nothing is known, once all the files are read, as a macro can be defined in any of them. In a namespace, a function without a
 * label is not noted.
 * @param sources The sources.
 */
static void settleLabels(Sources* sources) {
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        Scan* scan = &sources->m_scans[file];
        size_t count = 0;

        for (size_t i = 0; i < scan->m_functionCount; i++) {
            ScannedFunction function = scan->m_functions[i];
            bool isUnknown = function.m_label != NULL && isLabelUnknown(sources->m_scans, sources->m_fileCount, function.m_label);

            if (isUnknown) {
                free(function.m_label);
                function.m_label = NULL;
            }
            if (isUnknown && function.m_isInNamespace && !function.m_isExternC && function.m_macro == MACRO_NONE) {
                free(function.m_name);
            } else {
                scan->m_functions[count] = function;
                count++;
            }
        }

        scan->m_functionCount = count;
    }
}

bool readSources(Sources* sources, const MachineFile* machine, System system) {
    bool isRight = true;

    openSources(sources, machine, system);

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

    settleLabels(sources);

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

    settleLabels(sources);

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
 * Check whether a word is the symbol that the library looks for, as the program writes it: without the underscore of macOS.
 * @param word The word.
 * @param function The function that the machine names.
 * @return Whether it is.
 */
static bool isSymbol(const char* word, const FunctionName* function) {
    const char* prefix = function->m_isAction ? CS_ACTION_PREFIX : CS_EVALUATION_PREFIX;

    return strncmp(word, prefix, strlen(prefix)) == 0 && strcmp(word + strlen(prefix), function->m_name) == 0;
}

/**
 * Check whether the label of a declaration can be a symbol made from the name of a function.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param underscore What the system adds to the symbols of C.
 * @param prefix What comes before the name.
 * @param name The name.
 * @return Whether it can.
 */
static bool hasLabel(const Sources* sources, const ScannedFunction* scanned, const char* underscore, const char* prefix, const char* name) {
    if (scanned->m_label == NULL) {
        return false;
    }

    char* symbol = formatText("%s%s%s", underscore, prefix, name);
    bool isLabel = canBeSymbol(sources->m_scans, sources->m_fileCount, scanned->m_label, symbol);

    free(symbol);

    return isLabel;
}

/**
 * Check whether the label of a declaration gives a function its symbol on a system. A label is taken as it is, so on macOS it holds the
 * underscore.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @param system The system.
 * @return Whether it does.
 */
static bool isLabelOf(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function, System system) {
    return hasLabel(sources, scanned, system == SYSTEM_MACOS ? "_" : "", function->m_isAction ? CS_ACTION_PREFIX : CS_EVALUATION_PREFIX, function->m_name);
}

/**
 * Get the system that the code is not for.
 * @param sources The sources.
 * @return The other system.
 */
static System getOtherSystem(const Sources* sources) { return sources->m_system == SYSTEM_MACOS ? SYSTEM_LINUX : SYSTEM_MACOS; }

/**
 * Check whether a declaration has the label that gives a function its symbol on the other system, and cannot give it on this one.
 * @param sources The sources.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it does.
 */
static bool hasOtherLabel(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function) {
    return !isLabelOf(sources, scanned, function, sources->m_system) && isLabelOf(sources, scanned, function, getOtherSystem(sources));
}

bool hasOldLabel(const Sources* sources, const ScannedFunction* scanned, const FunctionName* function) {
    if (hasLabel(sources, scanned, "", "", function->m_name)) {
        return true;
    }

    return sources->m_system == SYSTEM_MACOS && hasLabel(sources, scanned, "_", "", function->m_name) && !hasLabel(sources, scanned, "", "", scanned->m_name);
}

/**
 * Check whether a file has what another one contains: it is this file, or it includes it, directly or by others that were read.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the other one.
 * @return Whether it has.
 */
static bool isReaching(const Sources* sources, size_t file, size_t other) {
    bool* reached = (bool*)growArray(NULL, 0, sources->m_fileCount * sizeof(bool));
    bool isChanged = true;

    for (size_t i = 0; i < sources->m_fileCount; i++) {
        reached[i] = i == file;
    }

    while (isChanged && !reached[other]) {
        isChanged = false;

        for (size_t i = 0; i < sources->m_fileCount; i++) {
            for (size_t next = 0; next < sources->m_fileCount && reached[i]; next++) {
                if (!reached[next] && isIncluding(sources, i, next)) {
                    reached[next] = true;
                    isChanged = true;
                }
            }
        }
    }

    bool isReached = reached[other];
    free(reached);

    return isReached;
}

/**
 * Check whether a declaration is about the same function as those of a file: it is in this file, or one of the two files includes the other.
 * @param sources The sources.
 * @param file The place of the file.
 * @param other The place of the file of the declaration.
 * @return Whether it is.
 */
static bool isSeen(const Sources* sources, size_t file, size_t other) { return isReaching(sources, file, other) || isReaching(sources, other, file); }

/**
 * Check whether a function has another symbol than the right one, by the label or the macro of some of its declarations.
 * @param sources The sources.
 * @param file The place of the file that has the function.
 * @param name The name that the program uses for it.
 * @param function The function that the machine names.
 * @return Whether it has some under this name, and none of them is right.
 */
static bool isRenamed(const Sources* sources, size_t file, const char* name, const FunctionName* function) {
    bool isLabelled = false;

    for (size_t other = 0; other < sources->m_fileCount; other++) {
        for (size_t i = 0; i < sources->m_scans[other].m_functionCount; i++) {
            const ScannedFunction* scanned = &sources->m_scans[other].m_functions[i];
            bool isNamed = strcmp(scanned->m_name, name) == 0 && (scanned->m_label != NULL || scanned->m_macro != MACRO_NONE);

            if (isNamed && isSeen(sources, file, other)) {
                if (hasSymbol(sources, other, scanned, function)) {
                    return false;
                }
                isLabelled = true;
            }
        }
    }

    return isLabelled;
}

/**
 * Check whether a declaration without a label is about a function that another one gives the label of the other system.
 * @param sources The sources.
 * @param file The place of the file.
 * @param name The name of the declaration.
 * @param function The function that the machine names.
 * @return Whether it is.
 */
static bool isLabelledElsewhere(const Sources* sources, size_t file, const char* name, const FunctionName* function) {
    bool isOther = false;

    for (size_t other = 0; other < sources->m_fileCount && !isOther; other++) {
        for (size_t i = 0; i < sources->m_scans[other].m_functionCount && !isOther; i++) {
            const ScannedFunction* scanned = &sources->m_scans[other].m_functions[i];
            isOther = strcmp(scanned->m_name, name) == 0 && isSeen(sources, file, other) && hasOtherLabel(sources, scanned, function);
        }
    }

    return isOther && isRenamed(sources, file, name, function);
}

/**
 * Check whether a declaration without a label has the symbol as its own name, in C, and no other declaration takes it away.
 * @param sources The sources.
 * @param file The place of the file.
 * @param scanned The declaration.
 * @param function The function that the machine names.
 * @return Whether it has.
 */
static bool isNamedAsSymbol(const Sources* sources, size_t file, const ScannedFunction* scanned, const FunctionName* function) {
    return scanned->m_label == NULL && isSymbol(scanned->m_name, function) && !isLabelledElsewhere(sources, file, scanned->m_name, function);
}

bool hasSymbol(const Sources* sources, size_t file, const ScannedFunction* scanned, const FunctionName* function) {
    if (scanned->m_macro != MACRO_NONE) {
        return (scanned->m_macro == MACRO_ACTION) == function->m_isAction && strcmp(scanned->m_name, function->m_name) == 0;
    }

    if (scanned->m_label != NULL) {
        return isLabelOf(sources, scanned, function, sources->m_system);
    }

    return isNamedAsSymbol(sources, file, scanned, function) && (scanned->m_isExternC || !isCompiledAsCpp(sources, file));
}

/**
 * Find how the files write a function.
 * @param sources The sources.
 * @param function The function.
 * @param name Receives the name that the program uses, unchanged for FORM_NONE.
 * @param place Receives the place of a file that has this form, unchanged for FORM_NONE.
 * @return The form. The right one wins, since the others then have another reason to be there. The label of the other system wins over
 * the plain name, which is how the definition of the same function is written.
 */
static FunctionForm findForm(const Sources* sources, const FunctionName* function, const char** name, size_t* place) {
    FunctionForm form = FORM_NONE;

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_functionCount; i++) {
            const ScannedFunction* scanned = &sources->m_scans[file].m_functions[i];
            bool isNamed = strcmp(scanned->m_name, function->m_name) == 0;

            if (hasSymbol(sources, file, scanned, function) || isNamedAsSymbol(sources, file, scanned, function)) {
                *name = scanned->m_name;
                *place = file;
                return FORM_RIGHT;
            }

            if (isNamed && scanned->m_macro != MACRO_NONE && form != FORM_OTHER_KIND) {
                form = FORM_OTHER_KIND;
                *place = file;
            } else if ((form == FORM_NONE || form == FORM_OLD) && hasOtherLabel(sources, scanned, function)) {
                form = FORM_OTHER_SYSTEM;
                *place = file;
            } else if (form == FORM_NONE && (isNamed || hasOldLabel(sources, scanned, function))) {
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
            presence.m_hasOtherLabel = presence.m_hasOtherLabel || hasOtherLabel(sources, scanned, function);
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
            all.m_hasOtherLabel = all.m_hasOtherLabel || one.m_hasOtherLabel;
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

/**
 * Find what the files have about a function under one of the names that the program uses, and what they miss.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The name that the program uses for it.
 * @param form How the files write it.
 * @param formPlace The place of a file that has this form.
 * @return What is known.
 */
static FunctionState getNamedState(const Sources* sources, const FunctionName* function, const char* name, FunctionForm form, size_t formPlace) {
    FunctionState state;

    memset(&state, 0, sizeof(state));
    state.m_form = form;
    state.m_isPlain = strcmp(name, function->m_name) == 0;
    state.m_place = SOURCE;
    state.m_header = findHeaderPresence(sources, function, name, &state.m_place);
    chooseUnit(sources, function, name, &state);

    const Presence* header = &state.m_header;
    const Presence* source = &state.m_source;
    bool isLocal = header->m_isStatic || source->m_isStatic || header->m_isInline || source->m_isInline;
    bool isSpecial = isLocal || header->m_isInNamespace || source->m_isInNamespace || !state.m_isPlain;
    bool isKnown = state.m_form == FORM_OLD || state.m_form == FORM_OTHER_SYSTEM || state.m_form == FORM_OTHER_KIND;

    state.m_place = source->m_isPresent ? state.m_unit : state.m_place;
    state.m_place = isKnown ? formPlace : state.m_place;
    state.m_isDeclarationMissing = !isKnown && !header->m_isPresent && !isSpecial && !source->m_isExternC && state.m_unit == SOURCE;
    state.m_isDefinitionMissing = !isKnown && !source->m_isPresent && !header->m_isDefined && !isSpecial;

    return state;
}

/**
 * Check whether a file defines a function in a namespace, without a label there: another declaration gives it.
 * @param sources The sources.
 * @param name The name that the program uses for it.
 * @return Whether one does.
 */
static bool isDefinedInNamespace(const Sources* sources, const char* name) {
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_hiddenCount; i++) {
            if (strcmp(sources->m_scans[file].m_hiddenNames[i], name) == 0) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Look for a function under the other names that the program uses, when the first one is not enough.
 * @param sources The sources.
 * @param function The function that the machine names.
 * @param name The first name.
 * @param first What is known of it.
 * @return What is known of a name that gives the symbol and is defined. Or else, when the function is missing, of one that is defined with the label of
 * the other system. Or else what was known.
 */
static FunctionState searchOtherNames(const Sources* sources, const FunctionName* function, const char* name, const FunctionState* first) {
    FunctionState state = *first;

    for (size_t file = 0; file < sources->m_fileCount; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_functionCount; i++) {
            const ScannedFunction* scanned = &sources->m_scans[file].m_functions[i];
            bool isOther = hasOtherLabel(sources, scanned, function);

            if (strcmp(scanned->m_name, name) == 0 || isRenamed(sources, file, scanned->m_name, function) != isOther || (!isOther && !hasSymbol(sources, file, scanned, function))) {
                continue;
            }

            FunctionState other = getNamedState(sources, function, scanned->m_name, isOther ? FORM_OTHER_SYSTEM : FORM_RIGHT, file);
            bool isHidden = scanned->m_label != NULL && scanned->m_isInNamespace && isDefinedInNamespace(sources, scanned->m_name);
            bool isDefined = other.m_header.m_isDefined || other.m_source.m_isDefined || isHidden;

            if (isDefined && !isOther && getReason(sources, &other) == NULL && !isRenamed(sources, other.m_unit, scanned->m_name, function)) {
                other.m_isDeclarationMissing = false;
                return other;
            }

            state = isDefined && isOther && state.m_isDefinitionMissing ? other : state;
        }
    }

    return state;
}

FunctionState getState(const Sources* sources, const FunctionName* function) {
    const char* name = function->m_name;
    size_t formPlace = SOURCE;
    FunctionForm form = findForm(sources, function, &name, &formPlace);
    FunctionState state = getNamedState(sources, function, name, form, formPlace);

    return state.m_form == FORM_RIGHT && getReason(sources, &state) != NULL ? searchOtherNames(sources, function, name, &state) : state;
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

/**
 * Check whether a source includes one of the headers that were read.
 * @param sources The sources.
 * @param file The place of the source.
 * @return Whether it does.
 */
static bool hasHeader(const Sources* sources, size_t file) {
    for (size_t other = 0; other < sources->m_fileCount; other++) {
        if (isHeaderFile(sources, other) && isIncluding(sources, file, other)) {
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
    bool isIncluded = source->m_hasOtherLabel ? hasHeader(sources, state->m_unit) : mayIncludeHeader(sources, state->m_unit);
    bool isFound = source->m_isDefined ? source->m_hasSymbol || (header->m_hasSymbol && isIncluded) : header->m_hasSymbol;

    if (state->m_form == FORM_OLD) {
        return OLD_FORM;
    }
    if (state->m_form == FORM_OTHER_SYSTEM) {
        return OTHER_SYSTEM;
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

    if (header->m_hasOtherLabel || source->m_hasOtherLabel) {
        return OTHER_SYSTEM;
    }

    return state->m_isPlain ? OLD_FORM : "needs extern \"C\" or an asm label";
}

bool isForOtherSystem(const Sources* sources, const FunctionName* function) {
    for (size_t file = 0; file < sources->m_fileCount; file++) {
        for (size_t i = 0; i < sources->m_scans[file].m_functionCount; i++) {
            if (hasOtherLabel(sources, &sources->m_scans[file].m_functions[i], function)) {
                return true;
            }
        }
    }

    return false;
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
                         strcmp(reason, OLD_FORM) == 0 ? ", see --convert" : "");
            code = EXIT_NOT_FOUND;
        }
    }

    return code;
}
