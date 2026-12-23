/*
 * File: machineFile.c
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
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

#include "machineFile.h"

#include <stdlib.h>
#include <string.h>

#include "loader/loader.h"
#include "paths.h"

/**
 * Stand for any action.
 */
static void anyAction(void) {}

/**
 * Stand for any evaluation.
 * @return 0.
 */
static int anyEvaluation(void) { return 0; }

/**
 * Accept the name of any action.
 * @param name The name.
 * @param action Receives a function.
 * @return CS_ERR_OK, or CS_ERR_MISSING_FUNCTION for no name.
 */
static CsError acceptAction(const char* name, void (**action)(void)) {
    *action = anyAction;

    return name != NULL ? CS_ERR_OK : CS_ERR_MISSING_FUNCTION;
}

/**
 * Accept the name of any evaluation.
 * @param name The name.
 * @param evaluation Receives a function.
 * @return CS_ERR_OK, or CS_ERR_MISSING_FUNCTION for no name.
 */
static CsError acceptEvaluation(const char* name, int (**evaluation)(void)) {
    *evaluation = anyEvaluation;

    return name != NULL ? CS_ERR_OK : CS_ERR_MISSING_FUNCTION;
}

/**
 * Check whether a word is in a list.
 * @param word The word.
 * @param list The words of the list, each between two spaces.
 * @return Whether it is there.
 */
static bool isInList(const char* word, const char* list) {
    char* wanted = formatText(" %s ", word);
    bool isFound = strstr(list, wanted) != NULL;

    free(wanted);

    return isFound;
}

bool isUsableName(const char* name, bool isCpp) {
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

    return !isInList(name, both) && !isInList(name, isCpp ? cpp : c);
}

/**
 * Read the path key: the header, then the source.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @param isOutsideAllowed Whether these files may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool readPaths(MachineFile* machine, const char* path, bool isOutsideAllowed) {
    const cJSON* paths = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->m_sm->m_data, "SM"), "path");
    const cJSON* header = cJSON_GetArrayItem(paths, 0);
    const cJSON* source = cJSON_GetArrayItem(paths, 1);

    if (!cJSON_IsArray(paths) || cJSON_GetArraySize(paths) != 2 || !cJSON_IsString(header) || !cJSON_IsString(source)) {
        printMessage("%s: SM.path must be the header and the source to complete, [\"robot.hpp\", \"robot.cpp\"] for example", path);
        return false;
    }

    machine->m_headerPath = header->valuestring;
    machine->m_sourcePath = source->valuestring;
    machine->m_isSourceCpp = isCppPath(machine->m_sourcePath);
    machine->m_isCpp = machine->m_isSourceCpp || isCppPath(machine->m_headerPath);

    if (!hasCodeExtension(machine->m_headerPath, true) || !hasCodeExtension(machine->m_sourcePath, false)) {
        printMessage("%s: SM.path must be a header (.h, .hpp, .hh or .hxx) then a source (.c, .cpp, .cc or .cxx), not %s and %s", path, machine->m_headerPath, machine->m_sourcePath);
        return false;
    }

    if (!isOutsideAllowed && (!isInCurrentFolder(machine->m_headerPath) || !isInCurrentFolder(machine->m_sourcePath))) {
        const char* outside = isInCurrentFolder(machine->m_headerPath) ? machine->m_sourcePath : machine->m_headerPath;
        printMessage("%s: %s is outside of the current folder. If you trust this machine, allow it with --allow-outside", path, outside);
        return false;
    }

    if (isSameFile(machine->m_headerPath, machine->m_sourcePath)) {
        printMessage("%s: SM.path must name two different files, and %s is %s", path, machine->m_headerPath, machine->m_sourcePath);
        return false;
    }

    if (strpbrk(machine->m_headerPath, "\"\\\r\n") != NULL) {
        printMessage("%s: the header cannot be included: its path contains a quote, a backslash or a newline", path);
        return false;
    }

    return true;
}

/**
 * Check one path of the key "sources".
 * @param machine The machine, with the paths that come before.
 * @param listed The path.
 * @param path The path to the JSON file, for the messages.
 * @param isOutsideAllowed Whether the file may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool checkListedPath(const MachineFile* machine, const char* listed, const char* path, bool isOutsideAllowed) {
    if (!hasCodeExtension(listed, true) && !hasCodeExtension(listed, false)) {
        printMessage("%s: SM.sources can only list headers (.h, .hpp, .hh or .hxx) and sources (.c, .cpp, .cc or .cxx), not \"%s\"", path, listed);
        return false;
    }

    if (!isOutsideAllowed && !isInCurrentFolder(listed)) {
        printMessage("%s: %s is outside of the current folder. If you trust this machine, allow it with --allow-outside", path, listed);
        return false;
    }

    if (isSameFile(listed, machine->m_headerPath) || isSameFile(listed, machine->m_sourcePath)) {
        printMessage("%s: SM.sources lists %s, which is already in SM.path", path, listed);
        return false;
    }

    for (size_t i = 0; i < machine->m_listedCount; i++) {
        if (isSameFile(listed, machine->m_listedPaths[i])) {
            printMessage("%s: SM.sources lists the same file twice: %s and %s", path, machine->m_listedPaths[i], listed);
            return false;
        }
    }

    return true;
}

/**
 * Read the key "sources", which may be absent: the other files of the program that contain functions of the machine.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @param isOutsideAllowed Whether these files may be out of the current folder.
 * @return Whether it is right; if not, a message was printed.
 */
static bool readListedPaths(MachineFile* machine, const char* path, bool isOutsideAllowed) {
    const cJSON* list = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->m_sm->m_data, "SM"), "sources");
    const cJSON* item = NULL;
    bool isRight = list == NULL || cJSON_IsArray(list);

    cJSON_ArrayForEach(item, list) { isRight = isRight && cJSON_IsString(item); }

    if (!isRight) {
        printMessage("%s: SM.sources must be a list of paths, [\"src/camera.cpp\"] for example", path);
        return false;
    }

    cJSON_ArrayForEach(item, list) {
        if (!checkListedPath(machine, item->valuestring, path, isOutsideAllowed)) {
            return false;
        }

        machine->m_listedPaths = (const char**)growArray((void*)machine->m_listedPaths, machine->m_listedCount, sizeof(char*));
        machine->m_listedPaths[machine->m_listedCount] = item->valuestring;
        machine->m_listedCount++;
    }

    return true;
}

/**
 * Add the name of a function, unless it is already there. The library already refused a name used both as an action and as an
 * evaluation.
 * @param machine The machine.
 * @param name The name.
 * @param isAction Whether it is an action, or an evaluation.
 * @param path The path to the JSON file, for the messages.
 * @return Whether the name is right; if not, a message was printed.
 */
static bool addName(MachineFile* machine, const char* name, bool isAction, const char* path) {
    for (size_t i = 0; i < machine->m_functionCount; i++) {
        if (strcmp(machine->m_functions[i].m_name, name) == 0) {
            return true;
        }
    }

    if (!isUsableName(name, machine->m_isCpp)) {
        printMessage("%s: \"%s\" cannot be the name of a %s function", path, name, machine->m_isCpp ? "C++" : "C");
        return false;
    }

    machine->m_functions = (FunctionName*)growArray(machine->m_functions, machine->m_functionCount, sizeof(FunctionName));
    machine->m_functions[machine->m_functionCount].m_name = name;
    machine->m_functions[machine->m_functionCount].m_isAction = isAction;
    machine->m_functionCount++;

    return true;
}

/**
 * Read the names of the functions. The library already checked that each state and each transition has one.
 * @param machine The machine.
 * @param path The path to the JSON file, for the messages.
 * @return Whether every name is right; if not, a message was printed for each wrong one.
 */
static bool readNames(MachineFile* machine, const char* path) {
    const cJSON* details = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(machine->m_sm->m_data, "SM"), "StateMachine");
    const cJSON* item = NULL;
    bool isRight = true;

    cJSON_ArrayForEach(item, cJSON_GetObjectItemCaseSensitive(details, "State")) { isRight = addName(machine, cJSON_GetObjectItemCaseSensitive(item, "action")->valuestring, true, path) && isRight; }

    cJSON_ArrayForEach(item, cJSON_GetObjectItemCaseSensitive(details, "Transition")) {
        isRight = addName(machine, cJSON_GetObjectItemCaseSensitive(item, "evaluation")->valuestring, false, path) && isRight;
    }

    const cJSON* variables = cJSON_GetObjectItemCaseSensitive(details, "Variable");
    machine->m_variables = cJSON_IsObject(variables) ? variables : NULL;

    return isRight;
}

ExitCode loadMachineFile(MachineFile* machine, const char* path, bool isOutsideAllowed) {
    const FunctionFinder finder = {acceptAction, acceptEvaluation};

    memset(machine, 0, sizeof(*machine));
    machine->m_sm = csCreateStateMachine("generateStateMachine");

    if (machine->m_sm == NULL) {
        printMessage("no memory");
        return EXIT_BAD_MACHINE;
    }

    if (loadMachine(machine->m_sm, path, false, &finder) != CS_ERR_OK) {
        printMessage("%s: %s", path, csGetError(machine->m_sm)->m_message);
        return EXIT_BAD_MACHINE;
    }

    bool isRight = readPaths(machine, path, isOutsideAllowed) && readListedPaths(machine, path, isOutsideAllowed) && readNames(machine, path);

    return isRight ? EXIT_DONE : EXIT_BAD_MACHINE;
}

void freeMachineFile(MachineFile* machine) {
    free(machine->m_functions);
    free((void*)machine->m_listedPaths);
    machine->m_functions = NULL;
    machine->m_listedPaths = NULL;
    csFreeStateMachine(&machine->m_sm);
}
