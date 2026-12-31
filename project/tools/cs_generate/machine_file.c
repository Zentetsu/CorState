/*
 * File: machine_file.c
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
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

#include "machine_file.h"

#include <stdlib.h>
#include <string.h>

#include "loader/loader.h"
#include "paths.h"

/**
 * Stand for any action.
 */
static void any_action(void) {}

/**
 * Stand for any evaluation.
 * @return 0.
 */
static int any_evaluation(void) { return 0; }

/**
 * Accept the name of any action.
 * @param name The name.
 * @param action Receives a function.
 * @return CS_ERR_OK, or CS_ERR_MISSING_FUNCTION for no name.
 */
static cs_err_t accept_action(const char* name, void (**action)(void)) {
    *action = any_action;

    return name != NULL ? CS_ERR_OK : CS_ERR_MISSING_FUNCTION;
}

/**
 * Accept the name of any evaluation.
 * @param name The name.
 * @param evaluation Receives a function.
 * @return CS_ERR_OK, or CS_ERR_MISSING_FUNCTION for no name.
 */
static cs_err_t accept_evaluation(const char* name, int (**evaluation)(void)) {
    *evaluation = any_evaluation;

    return name != NULL ? CS_ERR_OK : CS_ERR_MISSING_FUNCTION;
}

/**
 * Check whether a word is in a list.
 * @param word The word.
 * @param list The words of the list, each between two spaces.
 * @return Whether it is there.
 */
static bool is_in_list(const char* word, const char* list) {
    char* wanted = csg_util_format_text(" %s ", word);
    bool is_found = strstr(list, wanted) != NULL;

    free(wanted);

    return is_found;
}

bool csg_machine_file_is_usable_name(const char* name, bool is_cpp) {
    static const char* both =
        " main asm auto bool break case char const constexpr continue default do double else enum extern false float for goto if inline int long nullptr register return short signed sizeof static "
        "struct switch thread_local true typedef typeof union unsigned void volatile while ";
    static const char* c = " restrict _Alignas _Alignof _Atomic _Bool _Complex _Generic _Imaginary _Noreturn _Static_assert _Thread_local ";
    static const char* cpp =
        " alignas alignof and and_eq bitand bitor catch char8_t char16_t char32_t class co_await co_return co_yield compl concept consteval constinit const_cast decltype delete dynamic_cast "
        "explicit export friend mutable namespace new noexcept not not_eq operator or or_eq private protected public reinterpret_cast requires static_assert static_cast template this throw try "
        "typeid typename using virtual wchar_t xor xor_eq ";
    size_t length = strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");

    if (length == 0 || name[length] != '\0' || (name[0] >= '0' && name[0] <= '9')) {
        return false;
    }

    return !is_in_list(name, both) && !is_in_list(name, is_cpp ? cpp : c);
}

/**
 * Read the path key: the header, then the source.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @param is_outside_allowed Whether these files may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool read_paths(cs_machine_file_t* machine, const char* path, bool is_outside_allowed) {
    const cJSON* paths = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->sm->data, "SM"), "path");
    const cJSON* header = cJSON_GetArrayItem(paths, 0);
    const cJSON* source = cJSON_GetArrayItem(paths, 1);

    if (!cJSON_IsArray(paths) || cJSON_GetArraySize(paths) != 2 || !cJSON_IsString(header) || !cJSON_IsString(source)) {
        csg_util_print_message("%s: SM.path must be the header and the source to complete, [\"robot.hpp\", \"robot.cpp\"] for example", path);
        return false;
    }

    machine->header_path = header->valuestring;
    machine->source_path = source->valuestring;
    machine->is_source_cpp = csg_paths_is_cpp_path(machine->source_path);
    machine->is_cpp = machine->is_source_cpp || csg_paths_is_cpp_path(machine->header_path);

    if (!csg_paths_has_code_extension(machine->header_path, true) || !csg_paths_has_code_extension(machine->source_path, false)) {
        csg_util_print_message("%s: SM.path must be a header (.h, .hpp, .hh or .hxx) then a source (.c, .cpp, .cc or .cxx), not %s and %s", path, machine->header_path, machine->source_path);
        return false;
    }

    if (!is_outside_allowed && (!csg_paths_is_in_current_folder(machine->header_path) || !csg_paths_is_in_current_folder(machine->source_path))) {
        const char* outside = csg_paths_is_in_current_folder(machine->header_path) ? machine->source_path : machine->header_path;
        csg_util_print_message("%s: %s is outside of the current folder. If you trust this machine, allow it with --allow-outside", path, outside);
        return false;
    }

    if (csg_paths_is_same_file(machine->header_path, machine->source_path)) {
        csg_util_print_message("%s: SM.path must name two different files, and %s is %s", path, machine->header_path, machine->source_path);
        return false;
    }

    if (strpbrk(machine->header_path, "\"\\\r\n") != NULL) {
        csg_util_print_message("%s: the header cannot be included: its path contains a quote, a backslash or a newline", path);
        return false;
    }

    return true;
}

/**
 * Check one path of the key "sources".
 * @param machine The machine, with the paths that come before.
 * @param listed The path.
 * @param path The path to the JSON file, for the messages.
 * @param is_outside_allowed Whether the file may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool check_listed_path(const cs_machine_file_t* machine, const char* listed, const char* path, bool is_outside_allowed) {
    if (!csg_paths_has_code_extension(listed, true) && !csg_paths_has_code_extension(listed, false)) {
        csg_util_print_message("%s: SM.sources can only list headers (.h, .hpp, .hh or .hxx) and sources (.c, .cpp, .cc or .cxx), not \"%s\"", path, listed);
        return false;
    }

    if (!is_outside_allowed && !csg_paths_is_in_current_folder(listed)) {
        csg_util_print_message("%s: %s is outside of the current folder. If you trust this machine, allow it with --allow-outside", path, listed);
        return false;
    }

    if (csg_paths_is_same_file(listed, machine->header_path) || csg_paths_is_same_file(listed, machine->source_path)) {
        csg_util_print_message("%s: SM.sources lists %s, which is already in SM.path", path, listed);
        return false;
    }

    for (size_t i = 0; i < machine->listed_count; i++) {
        if (csg_paths_is_same_file(listed, machine->listed_paths[i])) {
            csg_util_print_message("%s: SM.sources lists the same file twice: %s and %s", path, machine->listed_paths[i], listed);
            return false;
        }
    }

    return true;
}

/**
 * Read the key "sources", which may be absent: the other files of the program that contain functions of the machine.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @param is_outside_allowed Whether these files may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool read_listed_paths(cs_machine_file_t* machine, const char* path, bool is_outside_allowed) {
    const cJSON* list = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->sm->data, "SM"), "sources");
    const cJSON* item = NULL;
    bool is_right = list == NULL || cJSON_IsArray(list);

    cJSON_ArrayForEach(item, list) { is_right = is_right && cJSON_IsString(item); }

    if (!is_right) {
        csg_util_print_message("%s: SM.sources must be a list of paths, [\"src/camera.cpp\"] for example", path);
        return false;
    }

    cJSON_ArrayForEach(item, list) {
        if (!check_listed_path(machine, item->valuestring, path, is_outside_allowed)) {
            return false;
        }

        machine->listed_paths = (const char**)csg_util_grow_array((void*)machine->listed_paths, machine->listed_count, sizeof(char*));
        machine->listed_paths[machine->listed_count] = item->valuestring;
        machine->listed_count++;
    }

    return true;
}

/**
 * Add the name of a function, unless it is already there. The library already refused a name used both as an action and as an
 * evaluation.
 * @param machine The machine.
 * @param name The name.
 * @param is_action Whether it is an action, or an evaluation.
 * @param path The path to the JSON file, for the messages.
 * @return Whether the name is right; if not, a message was printed.
 */
static bool add_name(cs_machine_file_t* machine, const char* name, bool is_action, const char* path) {
    for (size_t i = 0; i < machine->function_count; i++) {
        if (strcmp(machine->functions[i].name, name) == 0) {
            return true;
        }
    }

    if (!csg_machine_file_is_usable_name(name, machine->is_cpp)) {
        csg_util_print_message("%s: \"%s\" cannot be the name of a %s function", path, name, machine->is_cpp ? "C++" : "C");
        return false;
    }

    machine->functions = (cs_function_name_t*)csg_util_grow_array(machine->functions, machine->function_count, sizeof(cs_function_name_t));
    machine->functions[machine->function_count].name = name;
    machine->functions[machine->function_count].is_action = is_action;
    machine->function_count++;

    return true;
}

/**
 * Read the names of the functions. The library already checked that each state and each transition has one.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @return Whether every name is right; if not, a message was printed for each wrong one.
 */
static bool read_names(cs_machine_file_t* machine, const char* path) {
    const cJSON* details = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->sm->data, "SM"), "StateMachine");
    const cJSON* item = NULL;
    bool is_right = true;

    cJSON_ArrayForEach(item, cJSON_GetObjectItemCaseSensitive(details, "State")) {
        is_right = add_name(machine, cJSON_GetObjectItemCaseSensitive(item, "action")->valuestring, true, path) && is_right;
    }

    cJSON_ArrayForEach(item, cJSON_GetObjectItemCaseSensitive(details, "Transition")) {
        is_right = add_name(machine, cJSON_GetObjectItemCaseSensitive(item, "evaluation")->valuestring, false, path) && is_right;
    }

    const cJSON* variables = cJSON_GetObjectItemCaseSensitive(details, "Variable");
    machine->variables = cJSON_IsObject(variables) ? variables : NULL;

    return is_right;
}

cs_exit_code_t csg_machine_file_load(cs_machine_file_t* machine, const char* path, bool is_outside_allowed) {
    const cs_function_finder_t finder = {accept_action, accept_evaluation};

    memset(machine, 0, sizeof(*machine));
    machine->sm = cs_create_state_machine("cs_generate");

    if (machine->sm == NULL) {
        csg_util_print_message("no memory");
        return EXIT_BAD_MACHINE;
    }

    if (cs_loader_load_machine(machine->sm, path, false, &finder) != CS_ERR_OK) {
        csg_util_print_message("%s: %s", path, cs_get_error(machine->sm)->message);
        return EXIT_BAD_MACHINE;
    }

    bool is_right = read_paths(machine, path, is_outside_allowed) && read_listed_paths(machine, path, is_outside_allowed) && read_names(machine, path);

    return is_right ? EXIT_DONE : EXIT_BAD_MACHINE;
}

void csg_machine_file_free(cs_machine_file_t* machine) {
    free(machine->functions);
    free((void*)machine->listed_paths);
    machine->functions = NULL;
    machine->listed_paths = NULL;
    cs_free_state_machine(&machine->sm);
}
