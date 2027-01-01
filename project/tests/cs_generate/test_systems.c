/*
 * File: test_systems.c
 * Created Date: Friday, December 25th 2026, 2:10:32 pm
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
 * Copyright (c) 2026 Zentetsu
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

#include "cs_generate/tool_runner.h"
#include "unity.h"

/* The evaluations of the machine, found on every system. */
#define OTHERS_DECLARED "CS_EVALUATION(start);\nCS_EVALUATION(stop);\n"
#define OTHERS_DEFINED "CS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n"

#define OTHER_SYSTEM "label of another system"
#define OTHER_NAME "label of another name"

/* The ordinary stack, as ctest gives a larger one, and some seconds of processor, more with a sanitizer. A stack that is already smaller
 * and cannot grow stays. */
#define LIMITS "ulimit -S -s 8192 2>/dev/null; ulimit -t " CS_TEST_SECONDS "; "

/* What the command answers for a label, on each system. */
typedef struct {
    const char* label;      /* of the action move */
    const char* reasons[2]; /* for linux, then for macos; NULL when the function is found */
    int conversions[2];     /* the exit code of the conversion: 0 when it converts */
} label_row_t;

static const char* const systems[] = {"linux", "macos"};

static const label_row_t rows[] = {
    {"cs_action_move", {NULL, OTHER_SYSTEM}, {0, 1}},     {"_cs_action_move", {OTHER_SYSTEM, NULL}, {1, 0}},        {"move", {"old form", "old form"}, {0, 0}},
    {"_move", {"old form", "old form"}, {4, 0}},          {"cs_evaluation_move", {"old form", "old form"}, {4, 4}}, {"_cs_evaluation_move", {"old form", "old form"}, {4, 4}},
    {"cs_action_turn", {"old form", "old form"}, {4, 4}}, {"_cs_action_turn", {"old form", "old form"}, {4, 4}},
};

/**
 * Create a folder before each test.
 */
void setUp(void) { cs_tool_runner_open_folder(); }

/**
 * Remove it after each test.
 */
void tearDown(void) { cs_tool_runner_close_folder(); }

/**
 * Check the content of a file.
 * @param name The name of the file.
 * @param text The content expected.
 */
static void assert_file(const char* name, const char* text) {
    TEST_ASSERT_NOT_NULL_MESSAGE(cs_tool_runner_get_file(name), name);
    TEST_ASSERT_EQUAL_STRING(text, cs_tool_runner_get_file(name));
}

/**
 * Check that a file contains a text.
 * @param name The name of the file.
 * @param text The text.
 */
static void assert_contains(const char* name, const char* text) {
    TEST_ASSERT_NOT_NULL_MESSAGE(cs_tool_runner_get_file(name), name);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(cs_tool_runner_get_file(name), text), cs_tool_runner_get_file(name));
}

/**
 * Run the command for a system, on machine.json.
 * @param system The system.
 * @param options The other options.
 * @return Its exit code.
 */
static int run_for(const char* system, const char* options) {
    char arguments[256];

    snprintf(arguments, sizeof(arguments), "%s --system %s machine.json", options, system);

    return cs_tool_runner_run_tool(arguments);
}

/**
 * Write a machine and its two files.
 * @param is_cpp Whether they are in C++.
 * @param header The content of the header.
 * @param source The content of the source, after the #include of the header.
 */
static void put_robot(bool is_cpp, const char* header, const char* source) {
    char text[2048];

    cs_tool_runner_put_machine(is_cpp ? "robot.hpp" : "robot.h", is_cpp ? "robot.cpp" : "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file(is_cpp ? "robot.hpp" : "robot.h", header);
    snprintf(text, sizeof(text), "#include \"robot.%s\"\n%s", is_cpp ? "hpp" : "h", source);
    cs_tool_runner_put_file(is_cpp ? "robot.cpp" : "robot.c", text);
}

/**
 * Write a machine in C with its two files, and list a third one.
 * @param header The content of the header.
 * @param source The content of the source, with its #include.
 * @param name The name of the third file.
 * @param listed Its content.
 */
static void put_listed(const char* header, const char* source, const char* name, const char* listed) {
    char text[1024];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"sources\": [\"%s\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
             "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}",
             name);
    cs_tool_runner_put_file("machine.json", text);
    cs_tool_runner_put_file("robot.h", header);
    cs_tool_runner_put_file("robot.c", source);
    cs_tool_runner_put_file(name, listed);
}

/**
 * Check the answer of --check on the action move, for each system.
 * @param linux_reason The reason for linux, or NULL when the function is found.
 * @param macos_reason The one for macos.
 */
static void assert_reasons(const char* linux_reason, const char* macos_reason) {
    const char* const reasons[] = {linux_reason, macos_reason};
    char answer[128];

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(reason != NULL ? 1 : 0, run_for(systems[system], "--check"), systems[system]);
        assert_file("output", answer);
    }
}

/**
 * Read the four names that the header and the source can have, one after the other.
 * @param text Receives the contents.
 * @param size The size of the text.
 */
static void read_robot(char* text, size_t size) {
    const char* const names[] = {"robot.h", "robot.c", "robot.hpp", "robot.cpp"};

    *text = '\0';

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        const char* content = cs_tool_runner_get_file(names[i]);
        strncat(text, content != NULL ? content : "", size - strlen(text) - 1);
    }
}

/**
 * Check that a run changes neither the header nor the source.
 * @param system The system.
 * @param options The options.
 * @param code The exit code expected.
 */
static void assert_unchanged(const char* system, const char* options, int code) {
    char before[4096];
    char after[4096];

    read_robot(before, sizeof(before));
    TEST_ASSERT_EQUAL_INT_MESSAGE(code, run_for(system, options), before);
    read_robot(after, sizeof(after));
    TEST_ASSERT_EQUAL_STRING(before, after);
}

/**
 * Check that the conversion of a function that the library finds by its label only changes its plain definition, in the source.
 * @param system The system.
 * @param is_cpp Whether the files are in C++.
 */
static void assert_definition_converted(const char* system, bool is_cpp) {
    char header[1024];
    char source[512];

    snprintf(header, sizeof(header), "%s", cs_tool_runner_get_file(is_cpp ? "robot.hpp" : "robot.h"));
    snprintf(source, sizeof(source), "#include \"robot.%s\"\nCS_ACTION(move) {}\n" OTHERS_DEFINED, is_cpp ? "hpp" : "h");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, run_for(system, "--convert"), header);
    assert_file("output", is_cpp ? "converted robot.cpp: move\n" : "converted robot.c: move\n");
    assert_file(is_cpp ? "robot.hpp" : "robot.h", header);
    assert_file(is_cpp ? "robot.cpp" : "robot.c", source);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, run_for(system, "--check"), header);
}

/**
 * Check every use of the command on one label, for one system.
 * @param row The label and the answers.
 * @param system The place of the system.
 * @param is_cpp Whether the files are in C++.
 */
static void assert_row(const label_row_t* row, int system, bool is_cpp) {
    const char* reason = row->reasons[system];
    const char* name = systems[system];
    int code = reason != NULL ? 1 : 0;
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "#include <corstate/corstate.h>\nvoid move(void) asm(\"%s\");\n" OTHERS_DECLARED, row->label);
    snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
    put_robot(is_cpp, header, "void move(void) {}\n" OTHERS_DEFINED);

    TEST_ASSERT_EQUAL_INT_MESSAGE(code, run_for(name, "--check"), row->label);
    assert_file("output", answer);
    assert_unchanged(name, "", code);
    assert_file("output", "nothing to create\n");
    assert_unchanged(name, "--convert --dry-run", row->conversions[system]);

    if (reason == NULL) {
        assert_definition_converted(name, is_cpp);
    } else if (row->conversions[system] == 0) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, run_for(name, "--convert"), row->label);
        assert_file(is_cpp ? "robot.hpp" : "robot.h", "#include <corstate/corstate.h>\nCS_ACTION(move);\n" OTHERS_DECLARED);
        assert_contains(is_cpp ? "robot.cpp" : "robot.c", "CS_ACTION(move) {}\n");
        TEST_ASSERT_EQUAL_INT(0, run_for(name, "--check"));
    } else {
        assert_unchanged(name, "--convert", row->conversions[system]);
        assert_file("output", row->conversions[system] == 4 ? "" : "nothing to convert\n");
    }
}

/**
 * Each label on each system, in C and in C++.
 */
static void test_labels(void) {
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (int system = 0; system < 2; system++) {
            assert_row(&rows[i], system, false);
            assert_row(&rows[i], system, true);
        }
    }
}

/**
 * The labels of an evaluation follow the same rule.
 */
static void test_evaluation(void) {
    put_robot(true, "CS_ACTION(move);\nint start() asm(\"cs_evaluation_start\");\nint stop() asm(\"_cs_evaluation_stop\");\n",
              "CS_ACTION(move) {}\nint start() { return 1; }\nint stop() { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "stop\t" OTHER_SYSTEM "\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--check"));
    assert_file("output", "start\t" OTHER_SYSTEM "\n");

    put_robot(true, "CS_ACTION(move);\nint start() asm(\"_start\");\nCS_EVALUATION(stop);\n", "CS_ACTION(move) {}\nint start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--convert"));
    assert_contains("robot.hpp", "CS_EVALUATION(start);\n");

    put_robot(true, "CS_ACTION(move);\nint start() asm(CS_EVALUATION_PREFIX \"start\");\nCS_EVALUATION(stop);\n", "CS_ACTION(move) {}\nint start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    assert_unchanged("linux", "--check", 0);
    assert_file("output", "");
    assert_unchanged("macos", "--check", 1);
    assert_file("output", "start\t" OTHER_SYSTEM "\n");
}

/**
 * Only the label depends on the system: the macros, and a function written by hand without a label, are found on both.
 */
static void test_no_label(void) {
    for (int system = 0; system < 2; system++) {
        put_robot(true, "CS_ACTION(move);\nextern \"C\" int cs_evaluation_start();\nCS_EVALUATION(stop);\n",
                  "CS_ACTION(move) {}\nint cs_evaluation_start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
        TEST_ASSERT_EQUAL_INT(0, run_for(systems[system], "--check"));
        assert_unchanged(systems[system], "--convert", 0);
    }
}

/**
 * A function that only has a declaration with the label of the other system is not defined, whatever name the program gives it. With the
 * label of this one it is.
 */
static void test_creation(void) {
    const char* header = "#include <corstate/corstate.h>\nvoid startMove() asm(\"cs_action_move\");\n" OTHERS_DECLARED;

    put_robot(true, header, OTHERS_DEFINED);
    assert_unchanged("macos", "", 1);
    assert_contains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM "\n");

    put_robot(true, "#include <corstate/corstate.h>\nvoid move() asm(\"_cs_action_move\");\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assert_unchanged("linux", "", 1);
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", ""));
    assert_contains("robot.cpp", "CS_ACTION(move) {}\n");
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--check"));
}

/**
 * A program that writes the label of each system in a condition is right for both, and is not converted.
 */
static void test_both_labels(void) {
    for (int system = 0; system < 2; system++) {
        put_robot(true, "#ifdef __APPLE__\nvoid move() asm(\"_cs_action_move\");\n#else\nvoid move() asm(\"cs_action_move\");\n#endif\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
        TEST_ASSERT_EQUAL_INT(0, run_for(systems[system], "--check"));
        assert_unchanged(systems[system], "--convert", 0);
        assert_unchanged(systems[system], "", 0);
    }
}

/**
 * Check one label of the action move, in the header, against a plain definition.
 * @param label What asm has in its parentheses.
 * @param linux_reason The reason for linux, or NULL when the function is found.
 * @param macos_reason The one for macos.
 */
static void assert_parts(const char* label, const char* linux_reason, const char* macos_reason) {
    const char* const reasons[] = {linux_reason, macos_reason};
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "#include <corstate/corstate.h>\nvoid move(void) asm(%s);\n" OTHERS_DECLARED, label);
    put_robot(false, header, "void move(void) {}\n" OTHERS_DEFINED);

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        int code = reason != NULL ? 1 : 0;
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(code, run_for(systems[system], "--check"), label);
        assert_file("output", answer);
        assert_unchanged(systems[system], "", code);
        if (reason != NULL) {
            assert_unchanged(systems[system], "--convert", strcmp(reason, "old form") == 0 ? 4 : 1);
            continue;
        }

        assert_definition_converted(systems[system], false);
        put_robot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    }
}

/**
 * The texts of a label in several parts are joined, as the compiler does. A name that no file defines is nothing or the underscore.
 */
static void test_split_label(void) {
    assert_parts("\"_\" \"cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"\" \"cs_action_move\"", NULL, OTHER_SYSTEM);
    assert_parts("\"_cs_action_\" \"move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"cs_action_\" \"move\"", NULL, OTHER_SYSTEM);
    assert_parts("\"\" \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"x\" \"cs_action_move\"", "old form", "old form");
    assert_parts("\"_\" \"_cs_action_move\"", "old form", "old form");
    assert_parts("\"_\" \"move\"", "old form", "old form");

    assert_parts("CS_ACTION_PREFIX \"move\"", NULL, OTHER_SYSTEM);
    assert_parts("\"_\" CS_ACTION_PREFIX \"move\"", OTHER_SYSTEM, NULL);
    assert_parts("CS_EVALUATION_PREFIX \"move\"", "old form", "old form");

    assert_parts("UNKNOWN \"cs_action_move\"", NULL, NULL);
    assert_parts("UNKNOWN CS_ACTION_PREFIX \"move\"", NULL, NULL);
    assert_parts("UNKNOWN \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"_cs_action_move\" UNKNOWN", OTHER_SYSTEM, NULL);
    assert_parts("UNKNOWN \"move\"", "old form", "old form");
    assert_parts("UNKNOWN \"_action_move\"", "old form", "old form");
    assert_parts("UNKNOWN", "old form", "old form");

    assert_parts("\"\\x5f\" \"cs_action_move\"", NULL, NULL);
    assert_parts("\"\\x5f\" \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"\\137cs_action_move\"", "old form", "old form");
    assert_parts("\"cs_action_move\x01zzz\"", "old form", "old form");
    assert_parts("\"_cs_action_move\x01zzz\"", "old form", "old form");
    assert_parts("\"\x01wrong\x02_cs_action_move\"", "old form", "old form");
}

/**
 * A declaration may have a label in each branch of a condition, after the name of the function.
 */
static void test_label_per_branch(void) {
    put_robot(false, "void move(void)\n#ifdef __APPLE__\nasm(\"_cs_action_move\")\n#else\nasm(\"cs_action_move\")\n#endif\n;\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, NULL);
    put_robot(false, "void move(void)\n#ifdef __linux__\nasm(\"cs_action_move\")\n#elif defined(__APPLE__)\nasm(\"_cs_action_move\")\n#endif\n;\n" OTHERS_DECLARED,
              "void move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, NULL);
    put_robot(false, "void move(void)\n#if 0\nasm(\"cs_action_move\")\n#else\nasm(\"_cs_action_move\")\n#endif\n;\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_SYSTEM, NULL);
    put_robot(false, "CS_ACTION(move)\n#ifdef A\n__attribute__((cold))\n#endif\n;\nvoid cs_action_move(void)\n#ifdef A\n__attribute__((cold))\n#endif\n;\n" OTHERS_DECLARED,
              "void cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, NULL);
}

/**
 * A call in a label is as a name that no file defines, and may give its arguments too. What a condition holds may be there or not.
 */
static void test_calls_and_conditions(void) {
    assert_parts("TEXT(__USER_LABEL_PREFIX__) \"cs_action_move\"", NULL, NULL);
    assert_parts("TEXT(x) \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_parts("\"cs_action_move\" TEXT()", NULL, OTHER_SYSTEM);
    assert_parts("TEXT(\"cs_action_move\")", NULL, NULL);
    assert_parts("TEXT(\"_cs_action_move\")", OTHER_SYSTEM, NULL);
    assert_parts("TEXT(\"_\" \"cs_action_move\")", OTHER_SYSTEM, NULL);
    assert_parts("TEXT(A, TEXT(\"cs_action_\"), \"move\")", NULL, NULL);
    assert_parts("TEXT(x) \"cs_action_turn\"", "old form", "old form");
    assert_parts("TEXT(x) \"move\"", "old form", "old form");
    assert_parts("TEXT(cs_action_move)", "old form", "old form");
    assert_parts("\"cs_action_move\" + 0", NULL, OTHER_SYSTEM);

    assert_parts("\n#ifdef __APPLE__\n\"_\"\n#endif\n\"cs_action_move\"", NULL, NULL);
    assert_parts("\n#ifdef __APPLE__\n\"_cs_action_move\"\n#else\n\"cs_action_move\"\n#endif\n", NULL, NULL);
    assert_parts("\n#if 0\n\"cs_action_move\"\n#else\n\"_cs_action_move\"\n#endif\n", OTHER_SYSTEM, NULL);
    assert_parts("\n#ifdef A\n\"x\"\n#endif\n\"cs_action_turn\"", "old form", "old form");
}

/**
 * Such a label does not prevent the other functions from being converted.
 */
static void test_conversion_beside_call(void) {
    for (int system = 0; system < 2; system++) {
        put_robot(false, "#include <corstate/corstate.h>\nvoid move(void) __asm__(TEXT(__USER_LABEL_PREFIX__) \"cs_action_move\");\nint start(void);\nCS_EVALUATION(stop);\n",
                  "void move(void) {}\nint start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
        TEST_ASSERT_EQUAL_INT(0, run_for(systems[system], "--convert"));
        assert_file("robot.h", "#include <corstate/corstate.h>\nvoid move(void) __asm__(TEXT(__USER_LABEL_PREFIX__) \"cs_action_move\");\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
        assert_file("robot.c", "#include \"robot.h\"\nCS_ACTION(move) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    }
}

/**
 * Check the label of the action move, asm(U "cs_action_move") or another one, with macros that the header defines before it.
 * @param definitions The lines of the macros.
 * @param label What asm has in its parentheses.
 * @param linux_reason The reason for linux, or NULL when the function is found.
 * @param macos_reason The one for macos.
 */
static void assert_defined(const char* definitions, const char* label, const char* linux_reason, const char* macos_reason) {
    const char* const reasons[] = {linux_reason, macos_reason};
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "%svoid move(void) asm(%s);\n" OTHERS_DECLARED, definitions, label);
    put_robot(false, header, "void move(void) {}\n" OTHERS_DEFINED);

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(reason != NULL ? 1 : 0, run_for(systems[system], "--check"), header);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(answer, cs_tool_runner_get_file("output"), header);
    }
}

/**
 * A name that the files define as one text has this text. When they define it several times, one that makes the label right is enough.
 */
static void test_defined_names(void) {
    const char* label = "U \"cs_action_move\"";

    assert_defined("#define U \"_\"\n", label, OTHER_SYSTEM, NULL);
    assert_defined("#define U \"\"\n", label, NULL, OTHER_SYSTEM);
    assert_defined("#define U\n", label, NULL, OTHER_SYSTEM);
    assert_defined("#define U \"x\"\n", label, "old form", "old form");
    assert_defined("#ifdef __APPLE__\n#define U \"_\"\n#else\n#define U \"\"\n#endif\n", label, NULL, NULL);
    assert_defined("#ifdef __APPLE__\n#  define U /* one */ \"_\" // two\n#else\n#  define U\n#endif\n", label, NULL, NULL);
    assert_defined("#ifdef A\n#define U \"x\"\n#else\n#define U \"_\"\n#endif\n", label, OTHER_SYSTEM, NULL);
    assert_defined("#if 0\n#define U \"\"\n#endif\n#define U \"_\"\n", label, OTHER_SYSTEM, NULL);
    assert_defined("#define U \"_\"\n#define L U CS_ACTION_PREFIX \\\n \"move\"\n", "L", OTHER_SYSTEM, NULL);
    assert_defined("#define L \"cs_action_move\"\n", "L", NULL, OTHER_SYSTEM);
    assert_defined("#define UU \"x\"\n", label, NULL, NULL);
    assert_defined("#define U /* one */ \"\"\n", label, NULL, OTHER_SYSTEM);
    assert_defined("#define U/**/\"\"\n", label, NULL, OTHER_SYSTEM);
    assert_defined("#define A \"_\"\n#define B A\n", "A B \"cs_action_move\"", "old form", "old form");
    assert_defined("#define A \"_\"\n#define B A\n", "B A \"cs_action_move\"", "old form", "old form");
    assert_defined("#define A \"\"\n#define B A\n", "A B \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_defined("#define A \"\"\n#define B A\n", "B A \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_defined("#define U U \"_\"\n#define U\n", label, NULL, NULL);
    assert_defined("", "U V \"_action_move\"", "old form", "old form");
    assert_defined("#define U V \"cs\"\n", "U \"_action_move\"", "old form", "old form");

    assert_defined("#define U TEXT(_)\n", label, NULL, NULL);
    assert_defined("#define U __USER_LABEL_PREFIX__\n", label, NULL, NULL);
    assert_defined("#define U U\n", label, NULL, NULL);
    assert_defined("#define U V V\n#define V U U\n", label, NULL, NULL);
    assert_defined("#define U(x) \"x\"\n", label, NULL, NULL);
    assert_defined("#ifdef __linux__\n#define U \"\"\n#else\n#define U TEXT(__USER_LABEL_PREFIX__)\n#endif\n", label, NULL, NULL);
    assert_defined("#define U \"x\"\n#define V U\n#define V TEXT(_)\n", "V \"_cs_action_move\"", OTHER_SYSTEM, NULL);
    assert_defined("#define A B\n#define B C\n#define C D\n#define D E\n#define E F\n#define F G\n#define G H\n#define H I\n#define I J\n#define J \"_\"\n", "A \"cs_action_move\"", OTHER_SYSTEM,
                   NULL);
    assert_defined("#ifdef A\n#define U \"x\"\n#else\n#define U V\n#endif\n", label, NULL, NULL);
    assert_defined("#define P TEXT(cs)\n", "P \"_action_move\"", "old form", "old form");

    assert_defined("#define U \"_\"\n", "U \"move\"", "old form", "old form");
    assert_unchanged("linux", "--convert", 4);
    assert_unchanged("macos", "--convert", 4);
}

/**
 * Names that are defined several times by one another, or by themselves, are answered at once: each value is worked out once.
 */
static void test_many_definitions(void) {
    char definitions[2048] = "";
    char header[2560];

    for (int i = 0; i < 10; i++) {
        size_t length = strlen(definitions);
        snprintf(definitions + length, sizeof(definitions) - length, "#define U%d U%d U%d \"\"\n#define U%d \"\" U%d U%d\n#define U%d U%d U%d U%d\n#define U U U \"\"\n", i, i + 1, i + 1, i, i + 1,
                 i + 1, i, i + 1, i + 1, i);
    }

    snprintf(header, sizeof(header), "%s#define U10 \"\"\nvoid move(void) asm(U0 \"cs_action_move\" U);\n" OTHERS_DECLARED, definitions);
    put_robot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ulimit -t 5; '" CS_TOOL_PATH "' --check --system linux machine.json"));
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_command("ulimit -t 5; '" CS_TOOL_PATH "' --check --system macos machine.json"));
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
}

/**
 * Add a text several times to another one.
 * @param text The text to complete, which has room for them.
 * @param part The text to add, which may print its number, and then the next one.
 * @param count The number of times.
 */
static void repeat(char* text, const char* part, int count) {
    char* end = text + strlen(text);

    for (int i = 0; i < count; i++) {
        end += snprintf(end, 64, part, i, i + 1);
    }
}

/**
 * A label that nobody would write, very deep or with many names, is answered at once too, in an ordinary stack.
 */
static void test_huge_label(void) {
    static char header[300000];

    put_robot(false, "", "void move(void) {}\n" OTHERS_DEFINED);
    strcpy(header, "void move(void) asm(");
    repeat(header, "(", 100000);
    strcat(header, "\"_cs_action_move\"");
    repeat(header, ")", 100000);
    strcat(header, ");\n" OTHERS_DECLARED);
    cs_tool_runner_put_file("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command(LIMITS "'" CS_TOOL_PATH "' --check --system macos machine.json"));

    strcpy(header, "#define U0 \"_\"\n#define V0 \"\"\n");
    repeat(header, "#define V%2$d V%1$d\n", 300);
    strcat(header, "void move(void) asm(U0 ");
    repeat(header, "V%d ", 300);
    strcat(header, "\"cs_action_move\");\n" OTHERS_DECLARED);
    cs_tool_runner_put_file("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command(LIMITS "'" CS_TOOL_PATH "' --check --system macos machine.json"));
}

/**
 * A name can be defined in any file that is read: the source, or one of the key sources.
 */
static void test_defined_elsewhere(void) {
    const char* header = "#include \"system.h\"\nvoid move(void) asm(U \"cs_action_move\");\n" OTHERS_DECLARED;

    put_robot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    cs_tool_runner_put_file("system.h", "#define U \"_\"\n");
    TEST_ASSERT_EQUAL_INT(0, run_for("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--check"));

    cs_tool_runner_put_file("machine.json",
                            "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"sources\": [\"system.h\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
                            "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}");
    assert_unchanged("linux", "--check", 1);
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
    assert_unchanged("linux", "--convert", 1);
    assert_unchanged("macos", "--check", 0);

    put_robot(false, OTHERS_DECLARED, "#define U \"_\"\nvoid move(void) asm(U \"cs_action_move\");\nvoid move(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--check"));
}

/**
 * A label that joins to nothing, by a name too, is not a label. In a namespace, a function of extern "C" stays when its label is unknown.
 */
static void test_empty_label(void) {
    const char* const labels[] = {"asm(\"\")", "asm(U)", "asm(V U)"};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "#define U \"\"\n#define V U\nvoid cs_action_move(void) %s;\n" OTHERS_DECLARED, labels[i]);
        put_robot(false, text, OTHERS_DEFINED);
        assert_reasons("declared but not defined", "declared but not defined");
    }

    put_robot(true, "#include \"system.h\"\nnamespace robot {\nextern \"C\" void move() asm(SYMBOL);\n}\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assert_reasons("old form", "old form");
}

/**
 * In a namespace, only a function whose label is known counts.
 */
static void test_namespace_label(void) {
    put_robot(true, "namespace robot {\nvoid move() asm(LABEL);\n}\n" OTHERS_DECLARED, OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "move\tmissing\n");

    put_robot(true, "#define LABEL \"cs_action_move\"\nnamespace robot {\nvoid move() asm(LABEL);\n}\n" OTHERS_DECLARED, "namespace robot {\nvoid move() {}\n}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, run_for("linux", "--check"));
}

/**
 * A label in parts on another function says nothing of the action move, unless it holds its whole symbol.
 */
static void test_other_split_label(void) {
    put_robot(false, "void remove_(void) asm(PREFIX \"e\");\nvoid turn(void) asm(PREFIX \"n\" SUFFIX);\n" OTHERS_DECLARED, OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "move\tmissing\n");

    put_robot(false, "void go(void) asm(UNDERSCORE \"cs_action_move\");\n" OTHERS_DECLARED, "void go(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, run_for("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--check"));
}

/**
 * A right symbol is enough when the program also has another label, as the compilers do not agree on such code.
 */
static void test_right_and_other(void) {
    const char* const labels[] = {"move", "cs_action_turn", "cs_action_move", "_cs_action_move"};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        for (int system = 0; system < 2; system++) {
            snprintf(text, sizeof(text), "void move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
            put_robot(false, text, "CS_ACTION(move) {}\n" OTHERS_DEFINED);
            assert_unchanged(systems[system], "--check", 0);

            snprintf(text, sizeof(text), "void move(void) asm(\"%s\");\nvoid move(void) {}\n" OTHERS_DEFINED, labels[i]);
            put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, text);
            assert_unchanged(systems[system], "--check", 0);
        }
    }
}

/**
 * A function that the header and the source call by two names has one symbol: it is found, and nothing is created.
 */
static void test_two_names(void) {
    const char* const headers[] = {"CS_ACTION(move);\n", "void move(void) asm(\"_cs_action_move\");\n", "CS_ACTION(move);\nvoid go(void) asm(\"_cs_action_move\");\n"};
    const char* const sources[] = {"void cs_action_move(void) {}\n", "void cs_action_move(void) {}\n", "void go(void) {}\n"};
    char text[512];

    for (size_t i = 0; i < sizeof(headers) / sizeof(headers[0]); i++) {
        snprintf(text, sizeof(text), "%s" OTHERS_DECLARED, headers[i]);
        put_robot(false, text, "");
        snprintf(text, sizeof(text), "#include \"robot.h\"\n%s" OTHERS_DEFINED, sources[i]);
        cs_tool_runner_put_file("robot.c", text);
        assert_unchanged("macos", "--check", 0);
        assert_unchanged("macos", "", 0);
        assert_file("output", "nothing to create\n");
    }

    put_robot(false, "void cs_action_move(void);\n" OTHERS_DECLARED, "CS_ACTION(move) {}\n" OTHERS_DEFINED);
    assert_unchanged("linux", "--check", 0);
    assert_unchanged("linux", "", 0);

    put_robot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nextern \"C\" void cs_action_move();\n}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "move\tmissing\n");

    put_robot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "void cs_action_move() {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--check"));
    assert_file("output", "move\tmissing\n");

    put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "CS_ACTION(move);\nvoid go(void) asm(\"cs_action_move\");\nvoid go(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, "declared but not defined");
}

/**
 * The second name can be in a namespace, with its definition, which has no label of its own. Without a definition the function is missing.
 */
static void test_name_in_namespace(void) {
    put_robot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_cs_action_move\");\nvoid go() {}\n}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_SYSTEM, NULL);
    assert_unchanged("macos", "", 0);
    put_robot(true, "CS_ACTION(move);\nnamespace robot {\nvoid go() asm(\"_cs_action_move\");\n}\n" OTHERS_DECLARED, "namespace robot {\nvoid go() {}\n}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_SYSTEM, NULL);
    put_robot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_cs_action_move\");\nvoid other() {}\n}\n" OTHERS_DEFINED);
    assert_reasons("missing", "missing");
    put_robot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_cs_action_move\");\nvoid go();\n}\n" OTHERS_DEFINED);
    assert_reasons("missing", "missing");
}

/**
 * A label takes the symbol away from the files that see it: the source itself, or by another header that was read.
 */
static void test_label_seen(void) {
    const char* const labels[] = {"other_move", "_cs_action_move"};
    const char* const reasons[][2] = {{OTHER_NAME, OTHER_NAME}, {OTHER_SYSTEM, NULL}};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "CS_ACTION(move);\nvoid cs_action_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
        put_listed(text, "#include \"middle.h\"\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED, "middle.h", "#include \"robot.h\"\n");
        assert_reasons(reasons[i][0], reasons[i][1]);
    }

    put_robot(false, "void cs_action_move(void) asm(\"\\137cs_action_move\");\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assert_reasons(OTHER_NAME, OTHER_NAME);

    put_robot(false, "CS_ACTION(move);\nvoid cs_action_move(void);\n" OTHERS_DECLARED, "");
    cs_tool_runner_put_file("robot.c", "#include <corstate/corstate.h>\nvoid cs_action_move(void) asm(\"other_move\");\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_NAME, OTHER_NAME);
    assert_unchanged("linux", "", 1);
    assert_contains("errors", "move is left to you, and the machine will not load: " OTHER_NAME "\n");

    put_robot(false, "void cs_action_move(void);\n" OTHERS_DECLARED, "void cs_action_move(void) asm(\"cs_action_move\");\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, OTHER_SYSTEM);
}

/**
 * The label of an earlier declaration counts for the name of the symbol too: the definition after it has the symbol of the label.
 */
static void test_renamed_symbol(void) {
    const char* const labels[] = {"cs_action_move", "_cs_action_move", "_wrong_move"};
    const char* const reasons[][2] = {{NULL, OTHER_SYSTEM}, {OTHER_SYSTEM, NULL}, {OTHER_NAME, OTHER_NAME}};
    char text[512];
    char answer[128];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        for (int system = 0; system < 2; system++) {
            const char* reason = reasons[i][system];
            snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
            snprintf(text, sizeof(text), "void cs_action_move(void) asm(\"%s\");\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED, labels[i]);
            put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, text);
            assert_unchanged(systems[system], "--check", reason != NULL ? 1 : 0);
            assert_file("output", answer);
            assert_unchanged(systems[system], "", reason != NULL ? 1 : 0);
            snprintf(text, sizeof(text), "void cs_action_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
            put_robot(false, text, "void cs_action_move(void) {}\n" OTHERS_DEFINED);
            assert_unchanged(systems[system], "--check", reason != NULL ? 1 : 0);
            assert_file("output", answer);
        }
    }

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "CS_ACTION(move);\nvoid cs_action_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
        put_robot(false, text, "");
        cs_tool_runner_put_file("robot.c", "#include <corstate/corstate.h>\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED);
        assert_unchanged("linux", "--check", 0);
        assert_unchanged("macos", "--check", 0);
    }

    put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "void go(void) asm(\"cs_action_move\");\nvoid go(void) {}\n" OTHERS_DEFINED);
    assert_unchanged("macos", "", 1);
    assert_contains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM);
    put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "void go(void) asm(\"cs_action_move\");\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--check"));
    assert_file("output", "move\tmissing\n");
}

/**
 * The definition of cs_action_move has the right symbol when one of its labels is right, and another one when it has the macro of this name or when a
 * label is only in the header, which the source may include by a file that is not read.
 */
static void test_other_declarations(void) {
    put_listed(OTHERS_DECLARED, "#include \"robot.h\"\n#include \"other.c\"\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED, "other.c",
               "#ifdef __APPLE__\nvoid cs_action_move(void) asm(\"_cs_action_move\");\n#else\nvoid cs_action_move(void) asm(\"cs_action_move\");\n#endif\n");
    assert_reasons(NULL, NULL);

    put_robot(false, "CS_ACTION(move);\nCS_ACTION(cs_action_move);\n" OTHERS_DECLARED, "void cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons("missing", "missing");

    put_robot(true, "CS_ACTION(move);\nextern \"C\" void cs_action_move() asm(\"other_move\");\nextern \"C\" void cs_action_move();\n" OTHERS_DECLARED, "");
    cs_tool_runner_put_file("robot.cpp", "#include \"middle.hpp\"\nvoid cs_action_move() {}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_NAME, OTHER_NAME);

    put_robot(false, "CS_ACTION(cs_action_move);\n" OTHERS_DECLARED, "void cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons("missing", "missing");
}

/**
 * Check every use of the command on a function cs_action_move that has the label of another name, for each system: nothing changes.
 * @param is_cpp Whether the files are in C++.
 * @param header What the header has before the evaluations.
 * @param source What the source has before them.
 */
static void assert_other_name(bool is_cpp, const char* header, const char* source) {
    char text[1024];
    char body[1024];

    snprintf(text, sizeof(text), "#include <corstate/corstate.h>\n%s" OTHERS_DECLARED, header);
    snprintf(body, sizeof(body), "%s" OTHERS_DEFINED, source);
    put_robot(is_cpp, text, body);

    for (int system = 0; system < 2; system++) {
        assert_unchanged(systems[system], "--check", 1);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("move\t" OTHER_NAME "\n", cs_tool_runner_get_file("output"), text);
        assert_unchanged(systems[system], "", 1);
        assert_file("output", "nothing to create\n");
        assert_file("errors", "cs_generate: move is left to you, and the machine will not load: " OTHER_NAME "\n");
        assert_unchanged(systems[system], "--convert --dry-run", 1);
        assert_unchanged(systems[system], "--convert", 1);
        assert_file("output", "nothing to convert\n");
        assert_file("errors", "cs_generate: move is left to you, and the machine will not load: " OTHER_NAME "\n");
    }
}

/**
 * A function called as the symbol, with a label that is right for no system, is not found, wherever the label is.
 */
static void test_other_name(void) {
    const char* const labels[] = {
        "\"csAction_move\"",         "\"_csAction_move\"",        "\"other_name\"",           "\"move\"", "\"_move\"", "\"cs_evaluation_move\"", "\"cs_action_other\"", "\"csAction_\" \"move\"",
        "CS_ACTION_PREFIX \"turn\"", "UNKNOWN \"csAction_move\"", "TEXT(x) \"csAction_move\""};
    char declaration[256];
    char source[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(declaration, sizeof(declaration), "void cs_action_move(void) asm(%s);\n", labels[i]);
        snprintf(source, sizeof(source), "%svoid cs_action_move(void) {}\n", declaration);
        assert_other_name(false, declaration, "void cs_action_move(void) {}\n");
        assert_other_name(false, "", source);
        assert_other_name(false, "void cs_action_move(void);\n", source);
        assert_other_name(false, "CS_ACTION(move);\n", source);
        assert_other_name(true, declaration, "void cs_action_move() {}\n");

        snprintf(declaration, sizeof(declaration), "extern \"C\" void cs_action_move() asm(%s);\n", labels[i]);
        assert_other_name(true, declaration, "void cs_action_move() {}\n");
        assert_other_name(true, declaration, "");
    }

    put_robot(false, "CS_ACTION(move);\nint cs_evaluation_start(void) asm(\"csEvaluation_start\");\nCS_EVALUATION(stop);\n",
              "CS_ACTION(move) {}\nint cs_evaluation_start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "start\t" OTHER_NAME "\n");
}

/**
 * A label of another name gives way to a form that loads, to the macro of the other kind and to the label of the other system. It wins over the plain name.
 */
static void test_other_name_order(void) {
    const char* wrong = "void cs_action_move(void) asm(\"csAction_move\");\n";
    const char* const others[] = {"CS_ACTION(move);\n",
                                  "void go(void) asm(\"cs_action_move\");\n",
                                  "void go(void) asm(\"_cs_action_move\");\n",
                                  "void move(void);\n",
                                  "CS_EVALUATION(move);\n",
                                  "void cs_action_move(void) asm(\"cs_action_move\");\n",
                                  "void cs_action_move(void) asm(\"_cs_action_move\");\n"};
    const char* const bodies[] = {"CS_ACTION(move) {}\n", "void go(void) {}\n", "void go(void) {}\n", "void move(void) {}\n", "CS_EVALUATION(move) { return 1; }\n", "", ""};
    const char* const reasons[][2] = {{NULL, NULL}, {NULL, OTHER_SYSTEM}, {OTHER_SYSTEM, NULL}, {OTHER_NAME, OTHER_NAME}, {"wrong macro", "wrong macro"}, {NULL, OTHER_SYSTEM}, {OTHER_SYSTEM, NULL}};
    char header[512];
    char source[512];

    for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
        for (int is_first = 0; is_first < 2; is_first++) {
            snprintf(header, sizeof(header), "#ifdef A\n%s#else\n%s#endif\n" OTHERS_DECLARED, is_first ? wrong : others[i], is_first ? others[i] : wrong);
            snprintf(source, sizeof(source), "%svoid cs_action_move(void) {}\n" OTHERS_DEFINED, bodies[i]);
            put_robot(false, header, source);
            assert_reasons(reasons[i][0], reasons[i][1]);
            assert_unchanged("linux", "", reasons[i][0] != NULL ? 1 : 0);
            assert_unchanged("linux", "--convert", reasons[i][0] != NULL ? 1 : 0);
        }
    }

    put_robot(false, "CS_ACTION(move);\n" OTHERS_DECLARED,
              "void cs_action_move(void) asm(\"csAction_move\");\nvoid cs_action_move(void) {}\nvoid go(void) asm(\"_cs_action_move\");\nvoid go(void) {}\n" OTHERS_DEFINED);
    assert_reasons(OTHER_SYSTEM, NULL);
}

/**
 * The doubt goes to the program: a label that is not known, one in #if 0, and one that the source does not see say nothing. A label under a condition counts as written.
 */
static void test_other_name_doubt(void) {
    const char* const silent[] = {"void cs_action_move(void) asm(UNKNOWN);\n", "void cs_action_move(void) asm(TEXT(cs_action_move));\n",
                                  "#if 0\nvoid cs_action_move(void) asm(\"csAction_move\");\n#endif\n", "void cs_action_move(void) asm(UNKNOWN \"cs_action_move\");\n",
                                  "void cs_action_move(void)\n#ifdef A\nasm(\"csAction_move\")\n#elif defined(__APPLE__)\nasm(\"_cs_action_move\")\n#else\nasm(\"cs_action_move\")\n#endif\n;\n"};
    char header[512];

    for (size_t i = 0; i < sizeof(silent) / sizeof(silent[0]); i++) {
        snprintf(header, sizeof(header), "%s" OTHERS_DECLARED, silent[i]);
        put_robot(false, header, "void cs_action_move(void) {}\n" OTHERS_DEFINED);
        assert_reasons(NULL, NULL);
    }

    put_robot(false, "void cs_action_move(void) asm(\"csAction_move\");\n" OTHERS_DECLARED, "");
    cs_tool_runner_put_file("robot.c", "#include <corstate/corstate.h>\nvoid cs_action_move(void) {}\n" OTHERS_DEFINED);
    assert_reasons(NULL, NULL);

    assert_other_name(false, "#ifdef A\nvoid cs_action_move(void) asm(\"csAction_move\");\n#endif\n", "void cs_action_move(void) {}\n");
    assert_other_name(false, "void cs_action_move(void)\n#ifdef A\nasm(\"csAction_move\")\n#endif\n;\n", "void cs_action_move(void) {}\n");
    assert_other_name(false, "void cs_action_move(void) asm(\"\\x63s_action_move\");\n", "void cs_action_move(void) {}\n");
}

/**
 * The functions in the old form are converted next to one that has the label of another name, which stays, with the plain name beside it.
 */
static void test_other_name_conversion(void) {
    put_robot(false, "#include <corstate/corstate.h>\nvoid cs_action_move(void) asm(\"csAction_move\");\nint start(void);\nCS_EVALUATION(stop);\n",
              "void cs_action_move(void) {}\nvoid move(void) {}\nint start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--convert"));
    assert_file("robot.h", "#include <corstate/corstate.h>\nvoid cs_action_move(void) asm(\"csAction_move\");\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    assert_file("robot.c", "#include \"robot.h\"\nvoid cs_action_move(void) {}\nvoid move(void) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    assert_file("errors", "cs_generate: move is left to you, and the machine will not load: " OTHER_NAME "\n");

    put_listed(OTHERS_DECLARED, "#include \"robot.h\"\n" OTHERS_DEFINED, "camera.c", "void cs_action_move(void) asm(\"csAction_move\");\nvoid cs_action_move(void) {}\n");
    assert_unchanged("linux", "--check", 1);
    assert_file("output", "move\t" OTHER_NAME "\n");
    assert_contains("errors", "move: " OTHER_NAME " in camera.c\n");
}

/**
 * The label of the other system counts when a declaration without a label comes before it, in the header or in the source.
 */
static void test_plain_first(void) {
    put_robot(true, "#include <corstate/corstate.h>\nvoid move();\n" OTHERS_DECLARED, "void move() asm(\"cs_action_move\");\nvoid move() {}\n" OTHERS_DEFINED);
    assert_unchanged("macos", "--check", 1);
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
    assert_unchanged("macos", "--convert", 1);

    put_robot(true, "#include <corstate/corstate.h>\nvoid move();\nvoid move() asm(\"cs_action_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
    assert_unchanged("macos", "--check", 1);
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
    assert_unchanged("macos", "--convert", 1);
}

/**
 * The usage example of the tests, which has a label for each system, is right for both.
 */
static void test_usage(void) {
    const char* const commands[] = {"--check --system linux robot_hand.json", "--check --system macos robot_hand.json"};

    TEST_ASSERT_EQUAL_INT(
        0, cs_tool_runner_run_command("cp '" CS_TEST_SOURCE_DIR "/usage/robot_machine.hpp' '" CS_TEST_SOURCE_DIR "/usage/robot_machine.cpp' '" CS_TEST_SOURCE_DIR "/data/robot_hand.json' ."));

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool(commands[i]));
        assert_file("output", "");
    }
}

/**
 * The definition that the source labels for the other system is told so, even when the header has the right label and is not included.
 */
static void test_label_in_source(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "cs_start", "cs_stop");
    cs_tool_runner_put_file("robot.h", "void move(void) asm(\"_cs_action_move\");\n");
    cs_tool_runner_put_file("robot.c", "void move(void) asm(\"cs_action_move\");\nvoid move(void) {}\nint cs_evaluation_cs_start(void) { return 1; }\nint cs_evaluation_cs_stop(void) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--check"));
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
    assert_unchanged("macos", "--convert", 1);

    put_robot(true, "void move() asm(\"_cs_action_move\");\n" OTHERS_DECLARED, "");
    cs_tool_runner_put_file("robot.cpp", "#include \"other.hpp\"\nvoid move() asm(\"cs_action_move\");\nvoid move() {}\n" OTHERS_DEFINED);
    assert_unchanged("macos", "--check", 1);
    assert_file("output", "move\t" OTHER_SYSTEM "\n");

    put_listed("void move(void) asm(\"_cs_action_move\");\n" OTHERS_DECLARED,
               "#include <corstate/corstate.h>\n#include \"other.c\"\nvoid move(void) asm(\"cs_action_move\");\nvoid move(void) {}\n" OTHERS_DEFINED, "other.c", "int unused;\n");
    assert_reasons(NULL, OTHER_SYSTEM);
    put_listed("", "#include \"listed.h\"\nvoid move(void) asm(\"cs_action_move\");\nvoid move(void) {}\n" OTHERS_DEFINED, "listed.h", "void move(void) asm(\"_cs_action_move\");\n" OTHERS_DECLARED);
    assert_reasons(NULL, NULL);
}

/**
 * On macOS the function _move with the label "_move" is the old form of _move, and says nothing of move.
 */
static void test_underscored_name(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "_move", "stop");
    cs_tool_runner_put_file("robot.h", "void move(void) asm(\"_move\");\nint _move(void) asm(\"_move\");\nCS_EVALUATION(stop);\n");
    cs_tool_runner_put_file("robot.c", "#include \"robot.h\"\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--convert"));
    assert_contains("robot.h", "CS_ACTION(move);\nCS_EVALUATION(_move);\n");

    cs_tool_runner_put_file("robot.h", "int _move(void) asm(\"_move\");\nCS_EVALUATION(stop);\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--check"));
    assert_file("output", "move\tmissing\n_move\told form\n");

    put_robot(false, "void other(void) asm(\"_move\");\n" OTHERS_DECLARED, "void other(void) {}\n" OTHERS_DEFINED);
    assert_unchanged("macos", "--check", 1);
    assert_file("output", "move\told form\n");
    assert_unchanged("macos", "", 1);
    assert_unchanged("macos", "--convert", 4);
    assert_contains("errors", "robot.h:1: move cannot be converted, because of \"other\"");
    assert_unchanged("linux", "--check", 1);
    assert_file("output", "move\tmissing\n");
}

/**
 * The functions in the old form are converted next to one that has the label of the other system, which stays. One that cannot be
 * converted leaves every file as it was.
 */
static void test_mixed_conversion(void) {
    const char* source = "void move() {}\nint start() { return 1; }\nint stop() { return 1; }\n";

    put_robot(true, "#include <corstate/corstate.h>\nvoid move() asm(\"cs_action_move\");\nint start() asm(\"_start\");\nint stop() asm(\"stop\");\n", source);
    TEST_ASSERT_EQUAL_INT(1, run_for("macos", "--convert"));
    assert_file("robot.hpp", "#include <corstate/corstate.h>\nvoid move() asm(\"cs_action_move\");\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    assert_file("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    assert_file("errors", "cs_generate: move is left to you, and the machine will not load: " OTHER_SYSTEM "\n");

    put_robot(true, "void move() asm(\"_move\");\nint start() asm(\"cs_action_start\");\nint stop();\n", source);
    assert_unchanged("macos", "--convert", 4);
    assert_contains("errors", "robot.hpp:2: start cannot be converted, because of \"\"cs_action_start\"\"");

    put_robot(false, "void elsewhere(void) asm(\"_cs_action_move\");\nvoid move(void);\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assert_unchanged("linux", "--convert", 1);
    assert_contains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM);
}

/**
 * The files of the key sources follow the same rule, and the message names them.
 */
static void test_listed_file(void) {
    cs_tool_runner_put_file(
        "machine.json",
        "{\"SM\": {\"path\": [\"robot.hpp\", \"robot.cpp\"], \"sources\": [\"camera.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
        "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}");
    cs_tool_runner_put_file("robot.hpp", OTHERS_DECLARED);
    cs_tool_runner_put_file("robot.cpp", "#include \"robot.hpp\"\n" OTHERS_DEFINED);
    cs_tool_runner_put_file("camera.c", "void move(void) asm(\"_cs_action_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--check"));
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--convert"));
    assert_file("camera.c", "void move(void) asm(\"_cs_action_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(1, run_for("linux", "--check"));
    assert_file("output", "move\t" OTHER_SYSTEM "\n");
    assert_contains("errors", "move: " OTHER_SYSTEM " in camera.c\n");
    assert_unchanged("linux", "", 1);

    cs_tool_runner_put_file("camera.c", "void move(void) asm(\"_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(0, run_for("macos", "--convert"));
    assert_file("output", "converted camera.c: move, move\n");
    assert_file("camera.c", "#include <corstate/corstate.h>\n\nCS_ACTION(move);\nCS_ACTION(move) {}\n");
}

/**
 * The conversion looks at each declaration by itself: a plain one that has another reason is refused too, and nothing changes.
 */
static void test_other_reasons(void) {
    put_robot(false, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", "static void move(void) {}\nint start(void);\nint stop(void) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "move\tstatic\nstart\tdeclared but not defined\n");
    assert_unchanged(HOST_SYSTEM, "--convert", 4);
    assert_contains("errors", "robot.c:2: move cannot be converted, because of \"static\"");
}

/**
 * Without the option, the system is the one of the tests.
 */
static void test_default(void) {
    put_robot(true, "void move() asm(\"" HOST_UNDERSCORE "cs_action_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, run_for(HOST_SYSTEM, "--check"));
    TEST_ASSERT_EQUAL_INT(1, run_for(FOREIGN_SYSTEM, "--check"));
}

/**
 * The option goes anywhere among the others, and wants one of two values.
 */
static void test_option(void) {
    const char* const right[] = {"--system macos --check machine.json", "--check --system macos machine.json", "--check --system macos --allow-outside machine.json",
                                 "--check --system linux --system macos -f machine.json"};
    const char* const wrong[] = {"--system machine.json",
                                 "--system windows machine.json",
                                 "--system macOS machine.json",
                                 "--system linuxx machine.json",
                                 "--system linux-gnu machine.json",
                                 "--system macosx machine.json",
                                 "--system darwin machine.json",
                                 "--system '' machine.json",
                                 "--system=linux machine.json",
                                 "--check --system machine.json",
                                 "--system --check machine.json",
                                 "--system linux",
                                 "--system",
                                 "--check --system",
                                 "machine.json --system linux",
                                 "--convert --system bsd machine.json",
                                 "linux --system machine.json"};

    put_robot(true, "void move() asm(\"_cs_action_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);

    for (size_t i = 0; i < sizeof(right) / sizeof(right[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, cs_tool_runner_run_tool(right[i]), right[i]);
    }
    for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(2, cs_tool_runner_run_tool(wrong[i]), wrong[i]);
        assert_contains("errors", "--system linux|macos");
        assert_file("output", "");
    }
}

/**
 * Run the tests of the option --system.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_labels);
    RUN_TEST(test_evaluation);
    RUN_TEST(test_no_label);
    RUN_TEST(test_creation);
    RUN_TEST(test_both_labels);
    RUN_TEST(test_split_label);
    RUN_TEST(test_label_per_branch);
    RUN_TEST(test_calls_and_conditions);
    RUN_TEST(test_conversion_beside_call);
    RUN_TEST(test_defined_names);
    RUN_TEST(test_many_definitions);
    RUN_TEST(test_huge_label);
    RUN_TEST(test_defined_elsewhere);
    RUN_TEST(test_empty_label);
    RUN_TEST(test_namespace_label);
    RUN_TEST(test_other_split_label);
    RUN_TEST(test_right_and_other);
    RUN_TEST(test_two_names);
    RUN_TEST(test_name_in_namespace);
    RUN_TEST(test_label_seen);
    RUN_TEST(test_renamed_symbol);
    RUN_TEST(test_other_declarations);
    RUN_TEST(test_other_name);
    RUN_TEST(test_other_name_order);
    RUN_TEST(test_other_name_doubt);
    RUN_TEST(test_other_name_conversion);
    RUN_TEST(test_plain_first);
    RUN_TEST(test_usage);
    RUN_TEST(test_label_in_source);
    RUN_TEST(test_underscored_name);
    RUN_TEST(test_mixed_conversion);
    RUN_TEST(test_listed_file);
    RUN_TEST(test_other_reasons);
    RUN_TEST(test_default);
    RUN_TEST(test_option);

    return UNITY_END();
}
