/*
 * File: main.c
 * Created Date: Wednesday, December 18th 2024, 8:22:16 pm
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

#include "generator.h"
#include "machineFile.h"
#include "util.h"

/**
 * Print how to use the command.
 * @param stream Where to print it.
 */
static void printUsage(FILE* stream) {
    fputs(
        "Usage: generateStateMachine <file.json>          create the missing functions\n"
        "       generateStateMachine --check <file.json>  list them, and write nothing\n"
        "       generateStateMachine --help | --version\n",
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
        "functions are added to them. An action does nothing, and an evaluation returns 0.\n"
        "\n"
        "The paths of the header and of the source start from the current folder. They are C++ when one\n"
        "of them ends with .cpp, .cc, .cxx, .hpp, .hh or .hxx, and C otherwise.\n"
        "\n"
        "Exit codes:\n"
        "  0  nothing is missing, or everything was created\n"
        "  1  --check: functions are missing; they are listed on the standard output, one on each line\n"
        "  2  wrong command line\n"
        "  3  the machine file cannot be read, or is refused\n"
        "  4  the header or the source cannot be read, completed or written; neither has changed");
}

/**
 * Load a machine, then create or list its missing functions.
 * @param path The path to the JSON file.
 * @param isChecking Whether to list them only.
 * @return The exit code.
 */
static ExitCode run(const char* path, bool isChecking) {
    MachineFile machine;
    ExitCode code = loadMachineFile(&machine, path);

    if (code == EXIT_DONE) {
        code = isChecking ? listMissingFunctions(&machine) : createFunctions(&machine);
    }

    freeMachineFile(&machine);

    return code;
}

/**
 * Create the missing functions of a state machine (B20).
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

    if (argc == 2 && *option != '-' && *option != '\0') {
        return run(option, false);
    }

    if (argc == 3 && (strcmp(option, "--check") == 0 || strcmp(option, "-f") == 0)) {
        return run(argv[2], strcmp(option, "--check") == 0);
    }

    printUsage(stderr);

    return EXIT_USAGE;
}
