/*
 * File: generator.c
 * Created Date: Tuesday, December 22nd 2026, 4:44:54 pm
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

#include "generator.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "completion.h"
#include "scanner.h"
#include "textFile.h"

enum { HEADER, SOURCE, FILE_COUNT };

/* What the files have about one function: all its declarations and definitions together. */
typedef struct Presence {
    bool m_isPresent;
    bool m_isDefined;
    bool m_isStatic;
    bool m_isInline;
    bool m_isExternal; /* declared once at least without inline, or with extern: C then creates it */
    bool m_isExternC;
    bool m_isLabelled;
    bool m_isInNamespace;
    bool m_isUnsure; /* a macro or a condition may change what is known */
    bool m_hasAttribute;
    const char* m_otherName; /* the name in C++ of the function that has this name as its label, or NULL */
} Presence;

/* What is known of a function that the machine names. */
typedef struct FunctionState {
    Presence m_header;
    Presence m_source;
    bool m_isDeclarationMissing;
    bool m_isDefinitionMissing;
} FunctionState;

/* The two files of a machine, and what to add to them. */
typedef struct Generation {
    const MachineFile* m_machine;
    TextFile m_files[FILE_COUNT];
    Scan m_scans[FILE_COUNT];
    Additions m_additions[FILE_COUNT];
    char* m_names[FILE_COUNT]; /* what is added, for the user */
    bool m_isIncluding;        /* the source includes the header */
} Generation;

/**
 * Find what a file has about a function.
 * @param generation The generation.
 * @param file HEADER or SOURCE.
 * @param name The name of the function.
 * @return What it has.
 */
static Presence findFunction(const Generation* generation, int file, const char* name) {
    const Scan* scan = &generation->m_scans[file];
    size_t depth = findRegion(scan, generation->m_files[file].m_size).m_depth;
    Presence presence;

    memset(&presence, 0, sizeof(presence));

    for (size_t i = 0; i < scan->m_functionCount; i++) {
        const ScannedFunction* function = &scan->m_functions[i];

        if (strcmp(function->m_name, name) == 0) {
            presence.m_isPresent = true;
            presence.m_isDefined = presence.m_isDefined || function->m_isDefined;
            presence.m_isStatic = presence.m_isStatic || function->m_isStatic;
            presence.m_isInline = presence.m_isInline || function->m_isInline;
            presence.m_isExternal = presence.m_isExternal || !function->m_isInline || function->m_isExtern;
            presence.m_isExternC = presence.m_isExternC || function->m_isExternC;
            presence.m_isLabelled = presence.m_isLabelled || function->m_isLabelled;
            presence.m_isInNamespace = presence.m_isInNamespace || function->m_isInNamespace;
            presence.m_isUnsure = presence.m_isUnsure || function->m_isUnsure || function->m_depth != depth;
            presence.m_hasAttribute = presence.m_hasAttribute || function->m_hasAttribute;
            presence.m_otherName = function->m_otherName != NULL ? function->m_otherName : presence.m_otherName;
        }
    }

    return presence;
}

/**
 * Check whether a file uses a name outside of any function, for a variable for example.
 * @param scan What the file contains.
 * @param name The name.
 * @return Whether it does.
 */
static bool hasName(const Scan* scan, const char* name) {
    for (size_t i = 0; i < scan->m_nameCount; i++) {
        if (strcmp(scan->m_names[i], name) == 0) {
            return true;
        }
    }

    return false;
}

/**
 * Check whether a file includes another one. The folders are not compared.
 * @param scan What the file contains.
 * @param name The name of the other file, without folder.
 * @return Whether it does.
 */
static bool hasInclude(const Scan* scan, const char* name) {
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
 * Remove the last part of a path.
 * @param path The path, which starts with a slash. It is changed.
 */
static void removeLastPart(char* path) { *strrchr(path, '/') = '\0'; }

/**
 * Make a path absolute, without any part "." or "..".
 * @param path The path.
 * @return The path, to free.
 */
static char* getFullPath(const char* path) {
    char* folder = *path != '/' ? getcwd(NULL, 0) : NULL;
    char* full = formatText("%s/", folder != NULL && strcmp(folder, "/") != 0 ? folder : "");
    size_t length = 0;

    free(folder);

    for (const char* part = path; *part != '\0'; part += length + (part[length] == '/' ? 1 : 0)) {
        length = strcspn(part, "/");
        full[strlen(full) - 1] = '\0';

        if (length == 2 && strncmp(part, "..", 2) == 0) {
            if (*full != '\0') {
                removeLastPart(full);
            }
        } else if (length > 0 && !(length == 1 && *part == '.')) {
            char* longer = formatText("%s/%.*s", full, (int)length, part);
            free(full);
            full = longer;
        }

        char* closed = formatText("%s/", full);
        free(full);
        full = closed;
    }

    full[strlen(full) - 1] = '\0';

    return full;
}

/**
 * Get the path to the header from the folder of the source, as #include needs it.
 * @param header The path to the header.
 * @param source The path to the source.
 * @return The path, to free.
 */
static char* getRelativePath(const char* header, const char* source) {
    char* to = getFullPath(header);
    char* from = getFullPath(source);
    size_t common = 0;

    for (size_t i = 0; to[i] != '\0' && to[i] == from[i]; i++) {
        common = to[i] == '/' ? i + 1 : common;
    }

    char* path = copyText(to + common, strlen(to + common));

    for (const char* slash = strchr(from + common, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        char* longer = formatText("../%s", path);
        free(path);
        path = longer;
    }

    free(to);
    free(from);

    return path;
}

/**
 * Note that something is added to a file.
 * @param generation The generation.
 * @param file HEADER or SOURCE.
 * @param section The section.
 * @param line The line to add, which is freed.
 * @param name The name of what is added.
 */
static void add(Generation* generation, int file, Section section, char* line, const char* name) {
    char* names = generation->m_names[file];

    generation->m_additions[file].m_sections[section] = addLine(generation->m_additions[file].m_sections[section], line);
    generation->m_names[file] = names != NULL ? formatText("%s, %s", names, name) : formatText("%s", name);
    free(names);
    free(line);
}

/**
 * Write the declaration of a function. In C++, a label or extern "C" gives it the plain name that dlsym looks for (B13).
 * @param function The function.
 * @param isCpp Whether it is in C++, or in C.
 * @param isExternC Whether the source defines it as extern "C": the declaration must then be the same.
 * @return The declaration, to free.
 */
static char* getDeclaration(const FunctionName* function, bool isCpp, bool isExternC) {
    const char* type = function->m_isAction ? "void" : "int";
    const char* name = function->m_name;

    if (!isCpp) {
        return formatText("%s %s(void);", type, name);
    }

    return isExternC ? formatText("extern \"C\" %s %s();", type, name) : formatText("%s %s() asm(\"%s\");", type, name, name);
}

/**
 * Write the empty definition of a function. An evaluation is false, so the machine is blocked and says where (D1).
 * @param function The function.
 * @param isCpp Whether it is in C++, or in C.
 * @return The definition, to free.
 */
static char* getDefinition(const FunctionName* function, bool isCpp) {
    const char* parameters = isCpp ? "" : "void";

    return function->m_isAction ? formatText("void %s(%s) {}", function->m_name, parameters) : formatText("int %s(%s) { return 0; }", function->m_name, parameters);
}

/**
 * Add to what a file has about a function what it has about the same function under its name in C++.
 * @param generation The generation.
 * @param file HEADER or SOURCE.
 * @param otherName The name in C++.
 * @param presence What the file has, completed.
 */
static void addOtherName(const Generation* generation, int file, const char* otherName, Presence* presence) {
    Presence other = findFunction(generation, file, otherName);

    presence->m_isPresent = presence->m_isPresent || other.m_isPresent;
    presence->m_isDefined = presence->m_isDefined || other.m_isDefined;
    presence->m_isStatic = presence->m_isStatic || other.m_isStatic;
    presence->m_isInline = presence->m_isInline || other.m_isInline;
    presence->m_isExternal = presence->m_isExternal || other.m_isExternal;
    presence->m_isUnsure = presence->m_isUnsure || other.m_isUnsure;
    presence->m_hasAttribute = presence->m_hasAttribute || other.m_hasAttribute;
}

/**
 * Find what the two files have about a function, and what they miss: a declaration in the header, a definition in the
 * source. A function that is static, in a namespace, or that has another name in C++, is left to the user: another one would
 * contradict it.
 * @param generation The generation.
 * @param name The name of the function.
 * @return What is known.
 */
static FunctionState getState(const Generation* generation, const char* name) {
    FunctionState state = {findFunction(generation, HEADER, name), findFunction(generation, SOURCE, name), false, false};
    const char* otherName = state.m_header.m_otherName != NULL ? state.m_header.m_otherName : state.m_source.m_otherName;

    if (otherName != NULL) {
        addOtherName(generation, HEADER, otherName, &state.m_header);
        addOtherName(generation, SOURCE, otherName, &state.m_source);
    }

    const Presence* header = &state.m_header;
    const Presence* source = &state.m_source;
    bool isLocal = header->m_isStatic || source->m_isStatic || header->m_isInline || source->m_isInline;
    bool isSpecial = isLocal || header->m_isInNamespace || source->m_isInNamespace || otherName != NULL;

    state.m_isDeclarationMissing = !header->m_isPresent && !isSpecial;
    state.m_isDefinitionMissing = !source->m_isPresent && !header->m_isDefined && !isSpecial;

    return state;
}

/**
 * Tell why a function is not found by its name when the machine is loaded, although nothing about it is missing any more. Only
 * what the two files make certain is told: not what a macro, a condition or an attribute may change.
 * @param machine The machine.
 * @param state What is known of the function.
 * @param isHeaderSeen Whether the source may include the header, and so its labels.
 * @return The reason, one of those of the help, or NULL.
 */
static const char* getReason(const MachineFile* machine, const FunctionState* state, bool isHeaderSeen) {
    const Presence* header = &state->m_header;
    const Presence* source = &state->m_source;
    bool isSure = !header->m_isUnsure && !source->m_isUnsure;
    bool isInline = (header->m_isInline || source->m_isInline) && !header->m_hasAttribute && !source->m_hasAttribute;
    bool isExternal = !machine->m_isSourceCpp && (header->m_isExternal || source->m_isExternal);
    bool isLabelled = state->m_isDeclarationMissing || header->m_isLabelled || header->m_isExternC;
    bool isPlain = source->m_isLabelled || source->m_isExternC || (isLabelled && isHeaderSeen);

    if (!state->m_isDefinitionMissing && !header->m_isDefined && !source->m_isDefined) {
        return header->m_isInNamespace || source->m_isInNamespace ? NULL : "declared but not defined";
    }
    if (isSure && (header->m_isStatic || source->m_isStatic)) {
        return "static";
    }
    if (isSure && isInline && !isExternal) {
        return "inline";
    }

    return isSure && machine->m_isSourceCpp && !isPlain ? "needs extern \"C\" or an asm label" : NULL;
}

/**
 * Check whether a source may include the header: directly, or by any other header, which is not read.
 * @param generation The generation.
 * @return Whether it contains one #include at least.
 */
static bool mayIncludeHeader(const Generation* generation) {
    const Scan* scan = &generation->m_scans[SOURCE];

    for (size_t i = 0; i < scan->m_directiveCount; i++) {
        if (strncmp(scan->m_directives[i].m_keyword, "include", 7) == 0) {
            return true;
        }
    }

    return false;
}

/**
 * Work out what to add for a function: a declaration in the header, a definition in the source.
 * @param generation The generation.
 * @param function The function.
 */
static void planFunction(Generation* generation, const FunctionName* function) {
    bool isCpp = generation->m_machine->m_isCpp;
    Section section = function->m_isAction ? SECTION_STATE : SECTION_TRANSITION;
    FunctionState state = getState(generation, function->m_name);

    if (state.m_isDeclarationMissing) {
        add(generation, HEADER, section, getDeclaration(function, isCpp, state.m_source.m_isExternC), function->m_name);
    }
    if (state.m_isDefinitionMissing) {
        add(generation, SOURCE, section, getDefinition(function, isCpp), function->m_name);
    }
}

/**
 * Tell on the error output which functions are still not found by their names once the files are written.
 * @param generation The generation.
 * @return EXIT_DONE when there is none, or EXIT_NOT_FOUND.
 */
static ExitCode reportRemaining(const Generation* generation) {
    const MachineFile* machine = generation->m_machine;
    bool isHeaderSeen = generation->m_additions[SOURCE].m_include != NULL || mayIncludeHeader(generation);
    ExitCode code = EXIT_DONE;

    for (size_t i = 0; i < machine->m_functionCount; i++) {
        FunctionState state = getState(generation, machine->m_functions[i].m_name);
        const char* reason = getReason(machine, &state, isHeaderSeen);

        if (reason != NULL) {
            printMessage("%s is left to you, and the machine will not load: %s", machine->m_functions[i].m_name, reason);
            code = EXIT_NOT_FOUND;
        }
    }

    return code;
}

/**
 * Write a string of C++. The bytes that are not printable ASCII are kept, except the control characters.
 * @param text The content of the string.
 * @return The string with its quotes, to free.
 */
static char* getStringLiteral(const char* text) {
    char* literal = copyText("\"", 1);

    for (; *text != '\0'; text++) {
        bool isControl = (unsigned char)*text < 32 || *text == 127;
        char* longer = isControl ? formatText("%s\\%03o", literal, (unsigned)*text) : formatText("%s%s%c", literal, strchr("\"\\?", *text) != NULL ? "\\" : "", *text);
        free(literal);
        literal = longer;
    }

    char* closed = formatText("%s\"", literal);
    free(literal);

    return closed;
}

/**
 * Work out what to add for a variable. Only a value whose type is certain gives a variable: true, false, and a text in C++.
 * @param generation The generation.
 * @param variable The name and the value of the variable.
 */
static void planVariable(Generation* generation, const cJSON* variable) {
    bool isCpp = generation->m_machine->m_isCpp;
    bool isText = isCpp && cJSON_IsString(variable);
    const char* type = isText ? "std::string" : "bool";

    if (hasName(&generation->m_scans[HEADER], variable->string) || hasName(&generation->m_scans[SOURCE], variable->string)) {
        return;
    }

    if (!isText && !cJSON_IsBool(variable)) {
        printMessage("note: the variable %s is left to you: its value does not tell its type", variable->string);
        return;
    }

    if (!isUsableName(variable->string, isCpp)) {
        printMessage("note: the variable \"%s\" is left to you: this is not a name for a variable", variable->string);
        return;
    }

    char* value = isText ? getStringLiteral(variable->valuestring) : formatText("%s", cJSON_IsTrue(variable) ? "true" : "false");

    add(generation, HEADER, SECTION_VARIABLE, formatText("extern %s %s;", type, variable->string), variable->string);
    add(generation, SOURCE, SECTION_VARIABLE, formatText("%s %s = %s;", type, variable->string, value), variable->string);
    free(value);

    if (generation->m_additions[HEADER].m_include == NULL && isText && !hasInclude(&generation->m_scans[HEADER], "string")) {
        generation->m_additions[HEADER].m_include = formatText("#include <string>\n");
    } else if (!isCpp && generation->m_additions[HEADER].m_include == NULL && !hasInclude(&generation->m_scans[HEADER], "stdbool.h")) {
        generation->m_additions[HEADER].m_include = formatText("#include <stdbool.h>\n");
    }
}

/**
 * Warn that a C++ source does not include the header directly: its functions then have the labels of the header only if
 * another file includes it.
 * @param generation The generation.
 */
static void warnInclude(const Generation* generation) {
    if (generation->m_machine->m_isSourceCpp && !generation->m_isIncluding) {
        printMessage("warning: %s does not include %s", generation->m_files[SOURCE].m_path, generation->m_files[HEADER].m_path);
    }
}

/**
 * Work out the #include of the header. It is added to a source that lacks it when something else is added there, since the
 * definitions need the labels of the header.
 * @param generation The generation.
 */
static void planInclude(Generation* generation) {
    const char* header = generation->m_files[HEADER].m_path;
    const char* source = generation->m_files[SOURCE].m_path;

    if (generation->m_isIncluding) {
        return;
    }

    if (generation->m_names[SOURCE] == NULL) {
        warnInclude(generation);
        return;
    }

    char* path = getRelativePath(header, source);
    generation->m_additions[SOURCE].m_include = formatText("#include \"%s\"\n", path);
    free(path);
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
 * Read the two files of a machine.
 * @param generation The generation to fill.
 * @param machine The machine.
 * @return Whether they can be used; if not, a message was printed.
 */
static bool readFiles(Generation* generation, const MachineFile* machine) {
    bool isRight = true;

    memset(generation, 0, sizeof(*generation));
    generation->m_machine = machine;
    generation->m_files[HEADER].m_path = machine->m_headerPath;
    generation->m_files[SOURCE].m_path = machine->m_sourcePath;

    for (int file = 0; file < FILE_COUNT; file++) {
        if (!readTextFile(&generation->m_files[file])) {
            return false;
        }

        startFile(&generation->m_files[file], file == HEADER);
        generation->m_scans[file] = scanText(generation->m_files[file].m_text);

        if (generation->m_scans[file].m_problem != NULL) {
            printMessage("%s:%zu: %s, so it cannot be read safely", generation->m_files[file].m_path, generation->m_scans[file].m_problemLine, generation->m_scans[file].m_problem);
            isRight = false;
        }
    }

    generation->m_isIncluding = hasInclude(&generation->m_scans[SOURCE], getFileName(machine->m_headerPath));

    return isRight;
}

/**
 * Free a generation.
 * @param generation The generation.
 */
static void freeGeneration(Generation* generation) {
    for (int file = 0; file < FILE_COUNT; file++) {
        freeTextFile(&generation->m_files[file]);
        freeScan(&generation->m_scans[file]);
        freeAdditions(&generation->m_additions[file]);
        free(generation->m_names[file]);
    }
}

/**
 * Tell the user what was added to each file.
 * @param generation The generation.
 */
static void printAdditions(const Generation* generation) {
    for (int file = 0; file < FILE_COUNT; file++) {
        if (generation->m_names[file] != NULL) {
            printf("%s %s: %s\n", generation->m_files[file].m_exists ? "completed" : "created", generation->m_files[file].m_path, generation->m_names[file]);
        }
    }

    if (generation->m_names[HEADER] == NULL && generation->m_names[SOURCE] == NULL) {
        puts("nothing to create");
    }
}

ExitCode createFunctions(const MachineFile* machine) {
    Generation generation;
    const cJSON* variable = NULL;
    bool isRight = readFiles(&generation, machine);
    ExitCode code = EXIT_BAD_SOURCE;

    if (isRight) {
        for (size_t i = 0; i < machine->m_functionCount; i++) {
            planFunction(&generation, &machine->m_functions[i]);
        }
        cJSON_ArrayForEach(variable, machine->m_variables) { planVariable(&generation, variable); }
        planInclude(&generation);
    }

    for (int file = 0; file < FILE_COUNT && isRight; file++) {
        isRight = completeFile(&generation.m_files[file], &generation.m_scans[file], &generation.m_additions[file]);
    }

    if (isRight && writeTextFiles(generation.m_files, FILE_COUNT)) {
        printAdditions(&generation);
        code = reportRemaining(&generation);
    }

    freeGeneration(&generation);

    return code;
}

ExitCode checkMachine(const MachineFile* machine) {
    Generation generation;
    ExitCode code = readFiles(&generation, machine) ? EXIT_DONE : EXIT_BAD_SOURCE;

    for (size_t i = 0; i < machine->m_functionCount && code != EXIT_BAD_SOURCE; i++) {
        FunctionState state = getState(&generation, machine->m_functions[i].m_name);
        bool isMissing = state.m_isDeclarationMissing || state.m_isDefinitionMissing;
        const char* reason = isMissing ? "missing" : getReason(machine, &state, mayIncludeHeader(&generation));

        if (reason != NULL) {
            printf("%s\t%s\n", machine->m_functions[i].m_name, reason);
            code = EXIT_NOT_FOUND;
        }
    }

    if (code == EXIT_DONE) {
        warnInclude(&generation);
    }

    freeGeneration(&generation);

    return code;
}
