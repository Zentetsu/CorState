/*
 * File: generator.c
 * Created Date: Tuesday, December 22nd 2026, 4:44:54 pm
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

#include "generator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "completion.h"
#include "sources.h"
#include "variable.h"

/* What to add to the two files of a machine. */
typedef struct Generation {
    Sources m_sources;
    Additions m_additions[FILE_COUNT];
    char* m_names[FILE_COUNT]; /* what is added, for the user */
} Generation;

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
 * Work out what to add for a function: a declaration in the header, a definition in the source. An action does nothing. An
 * evaluation is false, so the machine is blocked and says where (D1).
 * @param generation The generation.
 * @param function The function.
 */
static void planFunction(Generation* generation, const FunctionName* function) {
    Section section = function->m_isAction ? SECTION_STATE : SECTION_TRANSITION;
    const char* macro = function->m_isAction ? "CS_ACTION" : "CS_EVALUATION";
    FunctionState state = getState(&generation->m_sources, function);

    if (state.m_isDeclarationMissing) {
        add(generation, HEADER, section, formatText("%s(%s);", macro, function->m_name), function->m_name);
        generation->m_sources.m_uses[HEADER].m_isUsing = true;
    }
    if (state.m_isDefinitionMissing) {
        add(generation, SOURCE, section, formatText("%s(%s) {%s}", macro, function->m_name, function->m_isAction ? "" : " return 0; "), function->m_name);
        generation->m_sources.m_uses[SOURCE].m_isUsing = true;
    }
}

/**
 * Check whether a name is the one of a function of a machine.
 * @param machine The machine.
 * @param name The name.
 * @return Whether it is.
 */
static bool isFunction(const MachineFile* machine, const char* name) {
    for (size_t i = 0; i < machine->m_functionCount; i++) {
        if (strcmp(machine->m_functions[i].m_name, name) == 0) {
            return true;
        }
    }

    return false;
}

/**
 * Add the #include of a header of the system or of the library to a file that lacks it.
 * @param generation The generation.
 * @param file HEADER or SOURCE.
 * @param name The name of the header, with its folder.
 */
static void addInclude(Generation* generation, int file, const char* name) {
    char** include = &generation->m_additions[file].m_include;
    char* line = formatText("#include <%s>\n", name);

    if (!hasInclude(&generation->m_sources.m_scans[file], name) && (*include == NULL || strstr(*include, line) == NULL)) {
        char* longer = formatText("%s%s", *include != NULL ? *include : "", line);
        free(*include);
        *include = longer;
    }

    free(line);
}

/**
 * Check whether the code of the user can have a variable. If not, a message is printed.
 * @param machine The machine.
 * @param name The name of the variable.
 * @return Whether its name is right, and is not the one of a function.
 */
static bool isPossible(const MachineFile* machine, const char* name) {
    if (!isUsableName(name, machine->m_isCpp)) {
        printMessage("note: the variable \"%s\" is left to you: this is not a name for a variable", name);
        return false;
    }

    if (isFunction(machine, name)) {
        printMessage("note: the variable %s is left to you: a function of the machine has this name", name);
        return false;
    }

    return true;
}

/**
 * Work out what to add for a variable that no file has yet: a declaration in the header, a definition with its value in the
 * source.
 * @param generation The generation.
 * @param variable The name and the value of the variable.
 */
static void planVariable(Generation* generation, const cJSON* variable) {
    const MachineFile* machine = generation->m_sources.m_machine;
    const char* name = variable->string;
    VariableCode code;

    if (hasName(&generation->m_sources, name) || !isPossible(machine, name)) {
        return;
    }

    const char* problem = describeVariable(variable, machine->m_isCpp, &code);

    if (problem != NULL) {
        printMessage("note: the variable %s is left to you: %s", name, problem);
        return;
    }

    add(generation, HEADER, SECTION_VARIABLE, formatText("extern %s %s;", code.m_type, name), name);
    add(generation, SOURCE, SECTION_VARIABLE, formatText("%s %s = %s;", code.m_type, name, code.m_value), name);
    free(code.m_value);

    if (code.m_include != NULL) {
        addInclude(generation, HEADER, code.m_include);
    }
}

/**
 * Work out the #include of the library and of the header. The source gets the one of the header, when it lacks it and something
 * else is added there: the variables need it, and its functions then agree with their declarations.
 * @param generation The generation.
 */
static void planIncludes(Generation* generation) {
    Sources* sources = &generation->m_sources;

    if (!sources->m_isIncluding && generation->m_names[SOURCE] != NULL) {
        char* path = getRelativePath(sources->m_files[HEADER].m_path, sources->m_files[SOURCE].m_path);
        generation->m_additions[SOURCE].m_include = formatText("#include \"%s\"\n", path);
        sources->m_isIncluding = true;
        free(path);
    }

    findMissingIncludes(sources);

    for (int file = 0; file < FILE_COUNT; file++) {
        if (sources->m_uses[file].m_isIncludeAdded) {
            addInclude(generation, file, "corstate/corstate.h");
        }
    }
}

/**
 * Tell the user what was added to each file.
 * @param generation The generation.
 */
static void printAdditions(const Generation* generation) {
    for (int file = 0; file < FILE_COUNT; file++) {
        if (generation->m_names[file] != NULL) {
            printf("%s %s: %s\n", generation->m_sources.m_files[file].m_exists ? "completed" : "created", generation->m_sources.m_files[file].m_path, generation->m_names[file]);
        }
    }

    if (generation->m_names[HEADER] == NULL && generation->m_names[SOURCE] == NULL) {
        puts("nothing to create");
    }
}

/**
 * Free a generation.
 * @param generation The generation.
 */
static void freeGeneration(Generation* generation) {
    freeSources(&generation->m_sources);

    for (int file = 0; file < FILE_COUNT; file++) {
        freeAdditions(&generation->m_additions[file]);
        free(generation->m_names[file]);
    }
}

ExitCode createFunctions(const MachineFile* machine, System system) {
    Generation generation;
    const cJSON* variable = NULL;
    ExitCode code = EXIT_BAD_SOURCE;

    memset(&generation, 0, sizeof(generation));
    bool isRight = readSources(&generation.m_sources, machine, system);

    if (isRight) {
        for (size_t i = 0; i < machine->m_functionCount; i++) {
            planFunction(&generation, &machine->m_functions[i]);
        }
        cJSON_ArrayForEach(variable, machine->m_variables) { planVariable(&generation, variable); }
        planIncludes(&generation);
    }

    for (int file = 0; file < FILE_COUNT && isRight; file++) {
        isRight = completeFile(&generation.m_sources.m_files[file], &generation.m_sources.m_scans[file], &generation.m_additions[file]);
    }

    if (isRight && writeTextFiles(generation.m_sources.m_files, FILE_COUNT)) {
        printAdditions(&generation);
        code = refreshSources(&generation.m_sources) ? reportRemaining(&generation.m_sources) : EXIT_BAD_SOURCE;
    }

    freeGeneration(&generation);

    return code;
}

ExitCode checkMachine(const MachineFile* machine, System system) {
    Sources sources;
    const cJSON* variable = NULL;
    ExitCode code = readSources(&sources, machine, system) ? EXIT_DONE : EXIT_BAD_SOURCE;

    for (size_t i = 0; i < machine->m_functionCount && code != EXIT_BAD_SOURCE; i++) {
        FunctionState state = getState(&sources, &machine->m_functions[i]);
        const char* reason = getReason(&sources, &state);

        if (reason != NULL) {
            const char* listed = getListedPlace(&sources, &state);
            printf("%s\t%s\n", machine->m_functions[i].m_name, reason);
            code = EXIT_NOT_FOUND;

            if (listed != NULL) {
                printMessage("note: %s: %s in %s", machine->m_functions[i].m_name, reason, listed);
            }
        }
    }

    const cJSON* variables = code != EXIT_BAD_SOURCE ? machine->m_variables : NULL;

    cJSON_ArrayForEach(variable, variables) {
        if (!hasName(&sources, variable->string) && isPossible(machine, variable->string)) {
            printf("%s\tvariable\n", variable->string);
        }
    }

    freeSources(&sources);

    return code;
}
