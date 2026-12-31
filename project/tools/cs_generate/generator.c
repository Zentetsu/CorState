/*
 * File: generator.c
 * Created Date: Tuesday, December 22nd 2026, 4:44:54 pm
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

#include "generator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "completion.h"
#include "sources.h"
#include "variable.h"

/* What to add to the two files of a machine. */
typedef struct {
    cs_sources_t sources;
    cs_additions_t additions[FILE_COUNT];
    char* names[FILE_COUNT]; /* what is added, for the user */
} generation_t;

/**
 * Remove the last part of a path.
 * @param path The path, which starts with a slash. It is changed.
 */
static void remove_last_part(char* path) { *strrchr(path, '/') = '\0'; }

/**
 * Make a path absolute, without any part "." or "..".
 * @param path The path.
 * @return The path, to free.
 */
static char* get_full_path(const char* path) {
    char* folder = *path != '/' ? getcwd(NULL, 0) : NULL;
    char* full = csg_util_format_text("%s/", folder != NULL && strcmp(folder, "/") != 0 ? folder : "");
    size_t length = 0;

    free(folder);

    for (const char* part = path; *part != '\0'; part += length + (part[length] == '/' ? 1 : 0)) {
        length = strcspn(part, "/");
        full[strlen(full) - 1] = '\0';

        if (length == 2 && strncmp(part, "..", 2) == 0) {
            if (*full != '\0') {
                remove_last_part(full);
            }
        } else if (length > 0 && !(length == 1 && *part == '.')) {
            char* longer = csg_util_format_text("%s/%.*s", full, (int)length, part);
            free(full);
            full = longer;
        }

        char* closed = csg_util_format_text("%s/", full);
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
static char* get_relative_path(const char* header, const char* source) {
    char* to = get_full_path(header);
    char* from = get_full_path(source);
    size_t common = 0;

    for (size_t i = 0; to[i] != '\0' && to[i] == from[i]; i++) {
        common = to[i] == '/' ? i + 1 : common;
    }

    char* path = csg_util_copy_text(to + common, strlen(to + common));

    for (const char* slash = strchr(from + common, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        char* longer = csg_util_format_text("../%s", path);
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
static void add(generation_t* generation, int file, cs_section_t section, char* line, const char* name) {
    char* names = generation->names[file];

    generation->additions[file].sections[section] = csg_completion_add_line(generation->additions[file].sections[section], line);
    generation->names[file] = names != NULL ? csg_util_format_text("%s, %s", names, name) : csg_util_format_text("%s", name);
    free(names);
    free(line);
}

/**
 * Work out what to add for a function: a declaration in the header, a definition in the source. An action does nothing. An
 * evaluation is false, so the machine is blocked and says where (D1).
 * @param generation The generation.
 * @param function The function.
 */
static void plan_function(generation_t* generation, const cs_function_name_t* function) {
    cs_section_t section = function->is_action ? SECTION_STATE : SECTION_TRANSITION;
    const char* macro = function->is_action ? "CS_ACTION" : "CS_EVALUATION";
    cs_function_state_t state = csg_sources_get_state(&generation->sources, function);

    if (state.is_declaration_missing) {
        add(generation, HEADER, section, csg_util_format_text("%s(%s);", macro, function->name), function->name);
        generation->sources.uses[HEADER].is_using = true;
    }
    if (state.is_definition_missing) {
        add(generation, SOURCE, section, csg_util_format_text("%s(%s) {%s}", macro, function->name, function->is_action ? "" : " return 0; "), function->name);
        generation->sources.uses[SOURCE].is_using = true;
    }
}

/**
 * Check whether a name is the one of a function of a machine.
 * @param machine The machine.
 * @param name The name.
 * @return Whether it is.
 */
static bool is_function(const cs_machine_file_t* machine, const char* name) {
    for (size_t i = 0; i < machine->function_count; i++) {
        if (strcmp(machine->functions[i].name, name) == 0) {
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
static void add_include(generation_t* generation, int file, const char* name) {
    char** include = &generation->additions[file].include;
    char* line = csg_util_format_text("#include <%s>\n", name);

    if (!csg_sources_has_include(&generation->sources.scans[file], name) && (*include == NULL || strstr(*include, line) == NULL)) {
        char* longer = csg_util_format_text("%s%s", *include != NULL ? *include : "", line);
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
static bool is_possible(const cs_machine_file_t* machine, const char* name) {
    if (!csg_machine_file_is_usable_name(name, machine->is_cpp)) {
        csg_util_print_message("note: the variable \"%s\" is left to you: this is not a name for a variable", name);
        return false;
    }

    if (is_function(machine, name)) {
        csg_util_print_message("note: the variable %s is left to you: a function of the machine has this name", name);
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
static void plan_variable(generation_t* generation, const cJSON* variable) {
    const cs_machine_file_t* machine = generation->sources.machine;
    const char* name = variable->string;
    cs_variable_code_t code;

    if (csg_sources_has_name(&generation->sources, name) || !is_possible(machine, name)) {
        return;
    }

    const char* problem = csg_variable_describe(variable, machine->is_cpp, &code);

    if (problem != NULL) {
        csg_util_print_message("note: the variable %s is left to you: %s", name, problem);
        return;
    }

    add(generation, HEADER, SECTION_VARIABLE, csg_util_format_text("extern %s %s;", code.type, name), name);
    add(generation, SOURCE, SECTION_VARIABLE, csg_util_format_text("%s %s = %s;", code.type, name, code.value), name);
    free(code.value);

    if (code.include != NULL) {
        add_include(generation, HEADER, code.include);
    }
}

/**
 * Work out the #include of the library and of the header. The source gets the one of the header, when it lacks it and something
 * else is added there: the variables need it, and its functions then agree with their declarations.
 * @param generation The generation.
 */
static void plan_includes(generation_t* generation) {
    cs_sources_t* sources = &generation->sources;

    if (!sources->is_including && generation->names[SOURCE] != NULL) {
        char* path = get_relative_path(sources->files[HEADER].path, sources->files[SOURCE].path);
        generation->additions[SOURCE].include = csg_util_format_text("#include \"%s\"\n", path);
        sources->is_including = true;
        free(path);
    }

    csg_sources_find_missing_includes(sources);

    for (int file = 0; file < FILE_COUNT; file++) {
        if (sources->uses[file].is_include_added) {
            add_include(generation, file, "corstate/corstate.h");
        }
    }
}

/**
 * Tell the user what was added to each file.
 * @param generation The generation.
 */
static void print_additions(const generation_t* generation) {
    for (int file = 0; file < FILE_COUNT; file++) {
        if (generation->names[file] != NULL) {
            printf("%s %s: %s\n", generation->sources.files[file].exists ? "completed" : "created", generation->sources.files[file].path, generation->names[file]);
        }
    }

    if (generation->names[HEADER] == NULL && generation->names[SOURCE] == NULL) {
        puts("nothing to create");
    }
}

/**
 * Free a generation.
 * @param generation The generation.
 */
static void free_generation(generation_t* generation) {
    csg_sources_free(&generation->sources);

    for (int file = 0; file < FILE_COUNT; file++) {
        csg_completion_free_additions(&generation->additions[file]);
        free(generation->names[file]);
    }
}

cs_exit_code_t csg_generator_create_functions(const cs_machine_file_t* machine, cs_system_t system) {
    generation_t generation;
    const cJSON* variable = NULL;
    cs_exit_code_t code = EXIT_BAD_SOURCE;

    memset(&generation, 0, sizeof(generation));
    bool is_right = csg_sources_read(&generation.sources, machine, system);

    if (is_right) {
        for (size_t i = 0; i < machine->function_count; i++) {
            plan_function(&generation, &machine->functions[i]);
        }
        cJSON_ArrayForEach(variable, machine->variables) { plan_variable(&generation, variable); }
        plan_includes(&generation);
    }

    for (int file = 0; file < FILE_COUNT && is_right; file++) {
        is_right = csg_completion_complete_file(&generation.sources.files[file], &generation.sources.scans[file], &generation.additions[file]);
    }

    if (is_right && csg_text_file_write_files(generation.sources.files, FILE_COUNT)) {
        print_additions(&generation);
        code = csg_sources_refresh(&generation.sources) ? csg_sources_report_remaining(&generation.sources) : EXIT_BAD_SOURCE;
    }

    free_generation(&generation);

    return code;
}

cs_exit_code_t csg_generator_check_machine(const cs_machine_file_t* machine, cs_system_t system) {
    cs_sources_t sources;
    const cJSON* variable = NULL;
    cs_exit_code_t code = csg_sources_read(&sources, machine, system) ? EXIT_DONE : EXIT_BAD_SOURCE;

    for (size_t i = 0; i < machine->function_count && code != EXIT_BAD_SOURCE; i++) {
        cs_function_state_t state = csg_sources_get_state(&sources, &machine->functions[i]);
        const char* reason = csg_sources_get_reason(&sources, &state);

        if (reason != NULL) {
            const char* listed = csg_sources_get_listed_place(&sources, &state);
            printf("%s\t%s\n", machine->functions[i].name, reason);
            code = EXIT_NOT_FOUND;

            if (listed != NULL) {
                csg_util_print_message("note: %s: %s in %s", machine->functions[i].name, reason, listed);
            }
        }
    }

    const cJSON* variables = code != EXIT_BAD_SOURCE ? machine->variables : NULL;

    cJSON_ArrayForEach(variable, variables) {
        if (!csg_sources_has_name(&sources, variable->string) && is_possible(machine, variable->string)) {
            printf("%s\tvariable\n", variable->string);
        }
    }

    csg_sources_free(&sources);

    return code;
}
