/*
 * File: main.c
 * Created Date: Wednesday, December 18th 2024, 8:22:16 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Sat Jan 02 2027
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
 * the Free Software Foundation, version 3.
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
#include "machine_file.h"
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
static void print_usage(FILE* stream) {
    fputs(
        "Usage: cs_generate [options] <file.json>                        create the missing functions\n"
        "       cs_generate --check [options] <file.json>                tell whether the functions will be found\n"
        "       cs_generate --convert [--dry-run] [options] <file.json>  rewrite the old functions\n"
        "       cs_generate --help | --version\n"
        "Options: --allow-outside, --system linux|macos\n",
        stream);
}

/**
 * Print the help.
 */
static void print_help(void) {
    print_usage(stdout);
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
        "the command runs on. Only a label written by hand depends on it: asm(\"cs_action_name\") is found on\n"
        "Linux, and asm(\"_cs_action_name\") on macOS. The macros are the same everywhere.\n"
        "Any other system is a wrong command line.\n"
        "\n"
        "--check writes no file. It prints a line for each function that the library would not find when\n"
        "the machine is loaded: its name, a tab, and one of these reasons:\n"
        "  missing                             it can be created by this command\n"
        "  old form                            it has its plain name only: --convert rewrites it\n"
        "  label of another system             its label, written by hand, is the right one for the other system\n"
        "  label of another name               it is called cs_action_name, and its label gives another symbol\n"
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
        "the label of another system or of another name is left as it is. The rest of these files does not\n"
        "change, and nothing is written when one of the other functions cannot be converted. With\n"
        "--dry-run, the changes are printed as a diff and nothing is written.\n"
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
typedef struct {
    bool is_checking;
    bool is_converting;
    bool is_dry_run;
    bool is_outside_allowed;
    cs_system_t system;
} options_t;

/**
 * Load a machine, then create, check or convert its functions.
 * @param path The path to the JSON file.
 * @param options The options.
 * @return The exit code.
 */
static cs_exit_code_t run(const char* path, const options_t* options) {
    cs_machine_file_t machine;
    cs_exit_code_t code = csg_machine_file_load(&machine, path, options->is_outside_allowed);

    if (code == EXIT_DONE && options->is_converting) {
        code = csg_conversion_convert_functions(&machine, options->system, options->is_dry_run);
    } else if (code == EXIT_DONE) {
        code = options->is_checking ? csg_generator_check_machine(&machine, options->system) : csg_generator_create_functions(&machine, options->system);
    }

    csg_machine_file_free(&machine);

    return code;
}

/**
 * Read the name of a system.
 * @param name The name.
 * @param system Receives the system, unchanged when the name is not one.
 * @return Whether it is linux or macos.
 */
static bool read_system(const char* name, cs_system_t* system) {
    bool is_macos = strcmp(name, "macos") == 0;
    bool is_right = is_macos || strcmp(name, "linux") == 0;

    *system = is_right ? (is_macos ? SYSTEM_MACOS : SYSTEM_LINUX) : *system;

    return is_right;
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
        print_help();
        return EXIT_DONE;
    }

    if (argc == 2 && (strcmp(option, "--version") == 0 || strcmp(option, "-v") == 0)) {
        printf("cs_generate %d.%d.%d\n", CS_VERSION_MAJOR, CS_VERSION_MINOR, CS_VERSION_PATCH);
        return EXIT_DONE;
    }

    options_t options = {false, false, false, false, HOST_SYSTEM};
    int index = 1;

    for (; index < argc - 1; index++) {
        if (strcmp(argv[index], "--check") == 0) {
            options.is_checking = true;
        } else if (strcmp(argv[index], "--allow-outside") == 0) {
            options.is_outside_allowed = true;
        } else if (strcmp(argv[index], "--convert") == 0) {
            options.is_converting = true;
        } else if (strcmp(argv[index], "--dry-run") == 0) {
            options.is_dry_run = true;
        } else if (strcmp(argv[index], "--system") == 0 && index + 1 < argc - 1 && read_system(argv[index + 1], &options.system)) {
            index++;
        } else if (strcmp(argv[index], "-f") != 0) {
            break;
        }
    }

    bool is_right = !(options.is_checking && options.is_converting) && (options.is_converting || !options.is_dry_run);

    if (!is_right || index != argc - 1 || *argv[index] == '-' || *argv[index] == '\0') {
        print_usage(stderr);
        return EXIT_USAGE;
    }

    return run(argv[index], &options);
}
