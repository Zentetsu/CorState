/*
 * File: main.c
 * Created Date: Wednesday, December 18th 2024, 8:22:16 pm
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
 * Copyright (c) 2024 Zentetsu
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

#include <stdio.h>
#include <string.h>

#include "conversion.h"
#include "generator.h"
#include "machineFile.h"
#include "util.h"

/* The system that the tool runs on. */
#ifdef __APPLE__
#define HOST_SYSTEM SYSTEM_MACOS
#else
#define HOST_SYSTEM SYSTEM_LINUX
#endif

/**
 * Print how to use the command.
 * @param stream Where to print it.
 */
static void printUsage(FILE* stream) {
    fputs(
        "Usage: generateStateMachine [options] <file.json>                        create the missing functions\n"
        "       generateStateMachine --check [options] <file.json>                tell whether the functions will be found\n"
        "       generateStateMachine --convert [--dry-run] [options] <file.json>  rewrite the old functions\n"
        "       generateStateMachine --help | --version\n"
        "Options: --allow-outside, --system linux|macos\n",
        stream);
}

/**
 * Print the help.
 */
static void printHelp(void) {
    printUsage(stdout);
    puts(
        "\n"
        "Creates the actions and the evaluations that a state machine names, and that the header and\n"
        "the source of its key \"path\" do not have yet. What these files contain is never changed: the\n"
        "functions are added to them. An action does nothing, and an evaluation returns 0. They are\n"
        "written CS_ACTION(name) and CS_EVALUATION(name), in C and in C++.\n"
        "\n"
        "The paths of the header and of the source start from the current folder. They are C++ when one\n"
        "of them ends with .cpp, .cc, .cxx, .hpp, .hh or .hxx, and C otherwise (.h, .c). Any other file is\n"
        "refused.\n"
        "\n"
        "The key \"sources\", next to \"path\", can list other headers and sources of the program. They are\n"
        "only read: what they contain is not created again.\n"
        "\n"
        "The variables that no file has yet are created too, from their values: bool, int, double, and\n"
        "const char* in C or std::string in C++. The others are left to you.\n"
        "\n"
        "--allow-outside accepts paths that lead out of the current folder. Without it they are refused,\n"
        "since a machine that you received would choose which of your files are changed.\n"
        "\n"
        "--system linux or --system macos tells which system the code is for. Without it, it is the one that\n"
        "the command runs on. Only a label written by hand depends on it: asm(\"csAction_name\") is found on\n"
        "Linux, and asm(\"_csAction_name\") on macOS. The macros are the same everywhere.\n"
        "Any other system is a wrong command line.\n"
        "\n"
        "--check writes no file. It prints a line for each function that the library would not find when\n"
        "the machine is loaded: its name, a tab, and one of these reasons:\n"
        "  missing                             it can be created by this command\n"
        "  old form                            it has its plain name only: --convert rewrites it\n"
        "  label of another system             its label, written by hand, is the right one for the other system\n"
        "  wrong macro                         an action has CS_EVALUATION, or the other way round\n"
        "  declared but not defined            no file defines it\n"
        "  static                              only its own file can use it\n"
        "  inline                              the compiler does not have to create it\n"
        "  needs extern \"C\" or an asm label    its symbol was written by hand, and C++ changes it\n"
        "The variables that no file has come after them, with the word variable. They do not change the\n"
        "exit code: loading does not need them.\n"
        "\n"
        "--convert rewrites with the macros the functions of the machine that are written in the old form,\n"
        "void name() asm(\"name\"), extern \"C\" void name() or void name(void), in the header, in the source\n"
        "and in the files of \"sources\". For macOS, asm(\"_name\") is the old form too. A function with\n"
        "the label of another system is left as it is. The rest of these files does not change, and nothing\n"
        "is written when one of the other functions cannot be converted. With --dry-run, the changes are\n"
        "printed as a diff and nothing is written.\n"
        "\n"
        "Exit codes:\n"
        "  0  every function is there, or was created or converted\n"
        "  1  the machine would not load: functions listed by --check, or left to you\n"
        "  2  wrong command line\n"
        "  3  the machine file cannot be read, or is refused\n"
        "  4  a header or a source cannot be read, completed, converted or written, or a file of\n"
        "     \"sources\" does not exist; none has changed, unless a message says so");
}

/* What the command line asks for. */
typedef struct Options {
    bool m_isChecking;
    bool m_isConverting;
    bool m_isDryRun;
    bool m_isOutsideAllowed;
    System m_system;
} Options;

/**
 * Load a machine, then create, check or convert its functions.
 * @param path The path to the JSON file.
 * @param options The options.
 * @return The exit code.
 */
static ExitCode run(const char* path, const Options* options) {
    MachineFile machine;
    ExitCode code = loadMachineFile(&machine, path, options->m_isOutsideAllowed);

    if (code == EXIT_DONE && options->m_isConverting) {
        code = convertFunctions(&machine, options->m_system, options->m_isDryRun);
    } else if (code == EXIT_DONE) {
        code = options->m_isChecking ? checkMachine(&machine, options->m_system) : createFunctions(&machine, options->m_system);
    }

    freeMachineFile(&machine);

    return code;
}

/**
 * Read the name of a system.
 * @param name The name.
 * @param system Receives the system, unchanged when the name is not one.
 * @return Whether it is linux or macos.
 */
static bool readSystem(const char* name, System* system) {
    bool isMacos = strcmp(name, "macos") == 0;
    bool isRight = isMacos || strcmp(name, "linux") == 0;

    *system = isRight ? (isMacos ? SYSTEM_MACOS : SYSTEM_LINUX) : *system;

    return isRight;
}

/**
 * Create, check or convert the functions of a state machine (B20). The options come before the file.
 * @param argc The number of arguments.
 * @param argv The arguments; -f before the file is accepted, as in version 1.
 * @return The exit code.
 */
int main(int argc, char* argv[]) {
    const char* option = argc > 1 ? argv[1] : "";

    if (argc == 2 && (strcmp(option, "--help") == 0 || strcmp(option, "-h") == 0)) {
        printHelp();
        return EXIT_DONE;
    }

    if (argc == 2 && (strcmp(option, "--version") == 0 || strcmp(option, "-v") == 0)) {
        printf("generateStateMachine %d.%d.%d\n", CS_VERSION_MAJOR, CS_VERSION_MINOR, CS_VERSION_PATCH);
        return EXIT_DONE;
    }

    Options options = {false, false, false, false, HOST_SYSTEM};
    int index = 1;

    for (; index < argc - 1; index++) {
        if (strcmp(argv[index], "--check") == 0) {
            options.m_isChecking = true;
        } else if (strcmp(argv[index], "--allow-outside") == 0) {
            options.m_isOutsideAllowed = true;
        } else if (strcmp(argv[index], "--convert") == 0) {
            options.m_isConverting = true;
        } else if (strcmp(argv[index], "--dry-run") == 0) {
            options.m_isDryRun = true;
        } else if (strcmp(argv[index], "--system") == 0 && index + 1 < argc - 1 && readSystem(argv[index + 1], &options.m_system)) {
            index++;
        } else if (strcmp(argv[index], "-f") != 0) {
            break;
        }
    }

    bool isRight = !(options.m_isChecking && options.m_isConverting) && (options.m_isConverting || !options.m_isDryRun);

    if (!isRight || index != argc - 1 || *argv[index] == '-' || *argv[index] == '\0') {
        printUsage(stderr);
        return EXIT_USAGE;
    }

    return run(argv[index], &options);
}
