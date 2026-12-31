/*
 * File: test_systems.c
 * Created Date: Friday, December 25th 2026, 2:10:32 pm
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

#include <stdio.h>
#include <string.h>

#include "generateStateMachine/toolRunner.h"
#include "unity.h"

/* The evaluations of the machine, found on every system. */
#define OTHERS_DECLARED "CS_EVALUATION(start);\nCS_EVALUATION(stop);\n"
#define OTHERS_DEFINED "CS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n"

#define OTHER_SYSTEM "label of another system"

/* The ordinary stack, as ctest gives a larger one, and some seconds. A stack that is already smaller and cannot grow stays. */
#define LIMITS "ulimit -S -s 8192 2>/dev/null; ulimit -t 5; "

/* What the command answers for a label, on each system. */
typedef struct LabelRow {
    const char* m_label;      /* of the action move */
    const char* m_reasons[2]; /* for linux, then for macos; NULL when the function is found */
    int m_conversions[2];     /* the exit code of the conversion: 0 when it converts */
} LabelRow;

static const char* const systems[] = {"linux", "macos"};

static const LabelRow rows[] = {
    {"csAction_move", {NULL, OTHER_SYSTEM}, {0, 1}},     {"_csAction_move", {OTHER_SYSTEM, NULL}, {1, 0}},        {"move", {"old form", "old form"}, {0, 0}},
    {"_move", {"old form", "old form"}, {4, 0}},         {"csEvaluation_move", {"old form", "old form"}, {4, 4}}, {"_csEvaluation_move", {"old form", "old form"}, {4, 4}},
    {"csAction_turn", {"old form", "old form"}, {4, 4}}, {"_csAction_turn", {"old form", "old form"}, {4, 4}},
};

/**
 * Create a folder before each test.
 */
void setUp(void) { openFolder(); }

/**
 * Remove it after each test.
 */
void tearDown(void) { closeFolder(); }

/**
 * Check the content of a file.
 * @param name The name of the file.
 * @param text The content expected.
 */
static void assertFile(const char* name, const char* text) {
    TEST_ASSERT_NOT_NULL_MESSAGE(getFile(name), name);
    TEST_ASSERT_EQUAL_STRING(text, getFile(name));
}

/**
 * Check that a file contains a text.
 * @param name The name of the file.
 * @param text The text.
 */
static void assertContains(const char* name, const char* text) {
    TEST_ASSERT_NOT_NULL_MESSAGE(getFile(name), name);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(getFile(name), text), getFile(name));
}

/**
 * Run the command for a system, on machine.json.
 * @param system The system.
 * @param options The other options.
 * @return Its exit code.
 */
static int runFor(const char* system, const char* options) {
    char arguments[256];

    snprintf(arguments, sizeof(arguments), "%s --system %s machine.json", options, system);

    return runTool(arguments);
}

/**
 * Write a machine and its two files.
 * @param isCpp Whether they are in C++.
 * @param header The content of the header.
 * @param source The content of the source, after the #include of the header.
 */
static void putRobot(bool isCpp, const char* header, const char* source) {
    char text[2048];

    putMachine(isCpp ? "robot.hpp" : "robot.h", isCpp ? "robot.cpp" : "robot.c", "move", "start", "stop");
    putFile(isCpp ? "robot.hpp" : "robot.h", header);
    snprintf(text, sizeof(text), "#include \"robot.%s\"\n%s", isCpp ? "hpp" : "h", source);
    putFile(isCpp ? "robot.cpp" : "robot.c", text);
}

/**
 * Write a machine in C with its two files, and list a third one.
 * @param header The content of the header.
 * @param source The content of the source, with its #include.
 * @param name The name of the third file.
 * @param listed Its content.
 */
static void putListed(const char* header, const char* source, const char* name, const char* listed) {
    char text[1024];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"sources\": [\"%s\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
             "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}",
             name);
    putFile("machine.json", text);
    putFile("robot.h", header);
    putFile("robot.c", source);
    putFile(name, listed);
}

/**
 * Check the answer of --check on the action move, for each system.
 * @param linuxReason The reason for linux, or NULL when the function is found.
 * @param macosReason The one for macos.
 */
static void assertReasons(const char* linuxReason, const char* macosReason) {
    const char* const reasons[] = {linuxReason, macosReason};
    char answer[128];

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(reason != NULL ? 1 : 0, runFor(systems[system], "--check"), systems[system]);
        assertFile("output", answer);
    }
}

/**
 * Read the four names that the header and the source can have, one after the other.
 * @param text Receives the contents.
 * @param size The size of the text.
 */
static void readRobot(char* text, size_t size) {
    const char* const names[] = {"robot.h", "robot.c", "robot.hpp", "robot.cpp"};

    *text = '\0';

    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        const char* content = getFile(names[i]);
        strncat(text, content != NULL ? content : "", size - strlen(text) - 1);
    }
}

/**
 * Check that a run changes neither the header nor the source.
 * @param system The system.
 * @param options The options.
 * @param code The exit code expected.
 */
static void assertUnchanged(const char* system, const char* options, int code) {
    char before[4096];
    char after[4096];

    readRobot(before, sizeof(before));
    TEST_ASSERT_EQUAL_INT_MESSAGE(code, runFor(system, options), before);
    readRobot(after, sizeof(after));
    TEST_ASSERT_EQUAL_STRING(before, after);
}

/**
 * Check that the conversion of a function that the library finds by its label only changes its plain definition, in the source.
 * @param system The system.
 * @param isCpp Whether the files are in C++.
 */
static void assertDefinitionConverted(const char* system, bool isCpp) {
    char header[1024];
    char source[512];

    snprintf(header, sizeof(header), "%s", getFile(isCpp ? "robot.hpp" : "robot.h"));
    snprintf(source, sizeof(source), "#include \"robot.%s\"\nCS_ACTION(move) {}\n" OTHERS_DEFINED, isCpp ? "hpp" : "h");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, runFor(system, "--convert"), header);
    assertFile("output", isCpp ? "converted robot.cpp: move\n" : "converted robot.c: move\n");
    assertFile(isCpp ? "robot.hpp" : "robot.h", header);
    assertFile(isCpp ? "robot.cpp" : "robot.c", source);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, runFor(system, "--check"), header);
}

/**
 * Check every use of the command on one label, for one system.
 * @param row The label and the answers.
 * @param system The place of the system.
 * @param isCpp Whether the files are in C++.
 */
static void assertRow(const LabelRow* row, int system, bool isCpp) {
    const char* reason = row->m_reasons[system];
    const char* name = systems[system];
    int code = reason != NULL ? 1 : 0;
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "#include <corstate/corstate.h>\nvoid move(void) asm(\"%s\");\n" OTHERS_DECLARED, row->m_label);
    snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
    putRobot(isCpp, header, "void move(void) {}\n" OTHERS_DEFINED);

    TEST_ASSERT_EQUAL_INT_MESSAGE(code, runFor(name, "--check"), row->m_label);
    assertFile("output", answer);
    assertUnchanged(name, "", code);
    assertFile("output", "nothing to create\n");
    assertUnchanged(name, "--convert --dry-run", row->m_conversions[system]);

    if (reason == NULL) {
        assertDefinitionConverted(name, isCpp);
    } else if (row->m_conversions[system] == 0) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, runFor(name, "--convert"), row->m_label);
        assertFile(isCpp ? "robot.hpp" : "robot.h", "#include <corstate/corstate.h>\nCS_ACTION(move);\n" OTHERS_DECLARED);
        assertContains(isCpp ? "robot.cpp" : "robot.c", "CS_ACTION(move) {}\n");
        TEST_ASSERT_EQUAL_INT(0, runFor(name, "--check"));
    } else {
        assertUnchanged(name, "--convert", row->m_conversions[system]);
        assertFile("output", row->m_conversions[system] == 4 ? "" : "nothing to convert\n");
    }
}

/**
 * Each label on each system, in C and in C++.
 */
static void testLabels(void) {
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        for (int system = 0; system < 2; system++) {
            assertRow(&rows[i], system, false);
            assertRow(&rows[i], system, true);
        }
    }
}

/**
 * The labels of an evaluation follow the same rule.
 */
static void testEvaluation(void) {
    putRobot(true, "CS_ACTION(move);\nint start() asm(\"csEvaluation_start\");\nint stop() asm(\"_csEvaluation_stop\");\n",
             "CS_ACTION(move) {}\nint start() { return 1; }\nint stop() { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    assertFile("output", "stop\t" OTHER_SYSTEM "\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--check"));
    assertFile("output", "start\t" OTHER_SYSTEM "\n");

    putRobot(true, "CS_ACTION(move);\nint start() asm(\"_start\");\nCS_EVALUATION(stop);\n", "CS_ACTION(move) {}\nint start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--convert"));
    assertContains("robot.hpp", "CS_EVALUATION(start);\n");

    putRobot(true, "CS_ACTION(move);\nint start() asm(CS_EVALUATION_PREFIX \"start\");\nCS_EVALUATION(stop);\n", "CS_ACTION(move) {}\nint start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    assertUnchanged("linux", "--check", 0);
    assertFile("output", "");
    assertUnchanged("macos", "--check", 1);
    assertFile("output", "start\t" OTHER_SYSTEM "\n");
}

/**
 * Only the label depends on the system: the macros, and a function written by hand without a label, are found on both.
 */
static void testNoLabel(void) {
    for (int system = 0; system < 2; system++) {
        putRobot(true, "CS_ACTION(move);\nextern \"C\" int csEvaluation_start();\nCS_EVALUATION(stop);\n",
                 "CS_ACTION(move) {}\nint csEvaluation_start() { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
        TEST_ASSERT_EQUAL_INT(0, runFor(systems[system], "--check"));
        assertUnchanged(systems[system], "--convert", 0);
    }
}

/**
 * A function that only has a declaration with the label of the other system is not defined, whatever name the program gives it. With the
 * label of this one it is.
 */
static void testCreation(void) {
    const char* header = "#include <corstate/corstate.h>\nvoid startMove() asm(\"csAction_move\");\n" OTHERS_DECLARED;

    putRobot(true, header, OTHERS_DEFINED);
    assertUnchanged("macos", "", 1);
    assertContains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM "\n");

    putRobot(true, "#include <corstate/corstate.h>\nvoid move() asm(\"_csAction_move\");\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assertUnchanged("linux", "", 1);
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", ""));
    assertContains("robot.cpp", "CS_ACTION(move) {}\n");
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--check"));
}

/**
 * A program that writes the label of each system in a condition is right for both, and is not converted.
 */
static void testBothLabels(void) {
    for (int system = 0; system < 2; system++) {
        putRobot(true, "#ifdef __APPLE__\nvoid move() asm(\"_csAction_move\");\n#else\nvoid move() asm(\"csAction_move\");\n#endif\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
        TEST_ASSERT_EQUAL_INT(0, runFor(systems[system], "--check"));
        assertUnchanged(systems[system], "--convert", 0);
        assertUnchanged(systems[system], "", 0);
    }
}

/**
 * Check one label of the action move, in the header, against a plain definition.
 * @param label What asm has in its parentheses.
 * @param linuxReason The reason for linux, or NULL when the function is found.
 * @param macosReason The one for macos.
 */
static void assertParts(const char* label, const char* linuxReason, const char* macosReason) {
    const char* const reasons[] = {linuxReason, macosReason};
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "#include <corstate/corstate.h>\nvoid move(void) asm(%s);\n" OTHERS_DECLARED, label);
    putRobot(false, header, "void move(void) {}\n" OTHERS_DEFINED);

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        int code = reason != NULL ? 1 : 0;
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(code, runFor(systems[system], "--check"), label);
        assertFile("output", answer);
        assertUnchanged(systems[system], "", code);
        if (reason != NULL) {
            assertUnchanged(systems[system], "--convert", strcmp(reason, "old form") == 0 ? 4 : 1);
            continue;
        }

        assertDefinitionConverted(systems[system], false);
        putRobot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    }
}

/**
 * The texts of a label in several parts are joined, as the compiler does. A name that no file defines is nothing or the underscore.
 */
static void testSplitLabel(void) {
    assertParts("\"_\" \"csAction_move\"", OTHER_SYSTEM, NULL);
    assertParts("\"\" \"csAction_move\"", NULL, OTHER_SYSTEM);
    assertParts("\"_csAction_\" \"move\"", OTHER_SYSTEM, NULL);
    assertParts("\"csAction_\" \"move\"", NULL, OTHER_SYSTEM);
    assertParts("\"\" \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertParts("\"x\" \"csAction_move\"", "old form", "old form");
    assertParts("\"_\" \"_csAction_move\"", "old form", "old form");
    assertParts("\"_\" \"move\"", "old form", "old form");

    assertParts("CS_ACTION_PREFIX \"move\"", NULL, OTHER_SYSTEM);
    assertParts("\"_\" CS_ACTION_PREFIX \"move\"", OTHER_SYSTEM, NULL);
    assertParts("CS_EVALUATION_PREFIX \"move\"", "old form", "old form");

    assertParts("UNKNOWN \"csAction_move\"", NULL, NULL);
    assertParts("UNKNOWN CS_ACTION_PREFIX \"move\"", NULL, NULL);
    assertParts("UNKNOWN \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertParts("\"_csAction_move\" UNKNOWN", OTHER_SYSTEM, NULL);
    assertParts("UNKNOWN \"move\"", "old form", "old form");
    assertParts("UNKNOWN \"Action_move\"", "old form", "old form");
    assertParts("UNKNOWN", "old form", "old form");

    assertParts("\"\\x5f\" \"csAction_move\"", NULL, NULL);
    assertParts("\"\\x5f\" \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertParts("\"\\137csAction_move\"", "old form", "old form");
    assertParts("\"csAction_move\x01zzz\"", "old form", "old form");
    assertParts("\"_csAction_move\x01zzz\"", "old form", "old form");
    assertParts("\"\x01wrong\x02_csAction_move\"", "old form", "old form");
}

/**
 * A declaration may have a label in each branch of a condition, after the name of the function.
 */
static void testLabelPerBranch(void) {
    putRobot(false, "void move(void)\n#ifdef __APPLE__\nasm(\"_csAction_move\")\n#else\nasm(\"csAction_move\")\n#endif\n;\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assertReasons(NULL, NULL);
    putRobot(false, "void move(void)\n#ifdef __linux__\nasm(\"csAction_move\")\n#elif defined(__APPLE__)\nasm(\"_csAction_move\")\n#endif\n;\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assertReasons(NULL, NULL);
    putRobot(false, "void move(void)\n#if 0\nasm(\"csAction_move\")\n#else\nasm(\"_csAction_move\")\n#endif\n;\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assertReasons(OTHER_SYSTEM, NULL);
    putRobot(false, "CS_ACTION(move)\n#ifdef A\n__attribute__((cold))\n#endif\n;\nvoid csAction_move(void)\n#ifdef A\n__attribute__((cold))\n#endif\n;\n" OTHERS_DECLARED,
             "void csAction_move(void) {}\n" OTHERS_DEFINED);
    assertReasons(NULL, NULL);
}

/**
 * A call in a label is as a name that no file defines, and may give its arguments too. What a condition holds may be there or not.
 */
static void testCallsAndConditions(void) {
    assertParts("TEXT(__USER_LABEL_PREFIX__) \"csAction_move\"", NULL, NULL);
    assertParts("TEXT(x) \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertParts("\"csAction_move\" TEXT()", NULL, OTHER_SYSTEM);
    assertParts("TEXT(\"csAction_move\")", NULL, NULL);
    assertParts("TEXT(\"_csAction_move\")", OTHER_SYSTEM, NULL);
    assertParts("TEXT(\"_\" \"csAction_move\")", OTHER_SYSTEM, NULL);
    assertParts("TEXT(A, TEXT(\"csAction_\"), \"move\")", NULL, NULL);
    assertParts("TEXT(x) \"csAction_turn\"", "old form", "old form");
    assertParts("TEXT(x) \"move\"", "old form", "old form");
    assertParts("TEXT(csAction_move)", "old form", "old form");
    assertParts("\"csAction_move\" + 0", NULL, OTHER_SYSTEM);

    assertParts("\n#ifdef __APPLE__\n\"_\"\n#endif\n\"csAction_move\"", NULL, NULL);
    assertParts("\n#ifdef __APPLE__\n\"_csAction_move\"\n#else\n\"csAction_move\"\n#endif\n", NULL, NULL);
    assertParts("\n#if 0\n\"csAction_move\"\n#else\n\"_csAction_move\"\n#endif\n", OTHER_SYSTEM, NULL);
    assertParts("\n#ifdef A\n\"x\"\n#endif\n\"csAction_turn\"", "old form", "old form");
}

/**
 * Such a label does not prevent the other functions from being converted.
 */
static void testConversionBesideCall(void) {
    for (int system = 0; system < 2; system++) {
        putRobot(false, "#include <corstate/corstate.h>\nvoid move(void) __asm__(TEXT(__USER_LABEL_PREFIX__) \"csAction_move\");\nint start(void);\nCS_EVALUATION(stop);\n",
                 "void move(void) {}\nint start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
        TEST_ASSERT_EQUAL_INT(0, runFor(systems[system], "--convert"));
        assertFile("robot.h", "#include <corstate/corstate.h>\nvoid move(void) __asm__(TEXT(__USER_LABEL_PREFIX__) \"csAction_move\");\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
        assertFile("robot.c", "#include \"robot.h\"\nCS_ACTION(move) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    }
}

/**
 * Check the label of the action move, asm(U "csAction_move") or another one, with macros that the header defines before it.
 * @param definitions The lines of the macros.
 * @param label What asm has in its parentheses.
 * @param linuxReason The reason for linux, or NULL when the function is found.
 * @param macosReason The one for macos.
 */
static void assertDefined(const char* definitions, const char* label, const char* linuxReason, const char* macosReason) {
    const char* const reasons[] = {linuxReason, macosReason};
    char header[512];
    char answer[128];

    snprintf(header, sizeof(header), "%svoid move(void) asm(%s);\n" OTHERS_DECLARED, definitions, label);
    putRobot(false, header, "void move(void) {}\n" OTHERS_DEFINED);

    for (int system = 0; system < 2; system++) {
        const char* reason = reasons[system];
        snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
        TEST_ASSERT_EQUAL_INT_MESSAGE(reason != NULL ? 1 : 0, runFor(systems[system], "--check"), header);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(answer, getFile("output"), header);
    }
}

/**
 * A name that the files define as one text has this text. When they define it several times, one that makes the label right is enough.
 */
static void testDefinedNames(void) {
    const char* label = "U \"csAction_move\"";

    assertDefined("#define U \"_\"\n", label, OTHER_SYSTEM, NULL);
    assertDefined("#define U \"\"\n", label, NULL, OTHER_SYSTEM);
    assertDefined("#define U\n", label, NULL, OTHER_SYSTEM);
    assertDefined("#define U \"x\"\n", label, "old form", "old form");
    assertDefined("#ifdef __APPLE__\n#define U \"_\"\n#else\n#define U \"\"\n#endif\n", label, NULL, NULL);
    assertDefined("#ifdef __APPLE__\n#  define U /* one */ \"_\" // two\n#else\n#  define U\n#endif\n", label, NULL, NULL);
    assertDefined("#ifdef A\n#define U \"x\"\n#else\n#define U \"_\"\n#endif\n", label, OTHER_SYSTEM, NULL);
    assertDefined("#if 0\n#define U \"\"\n#endif\n#define U \"_\"\n", label, OTHER_SYSTEM, NULL);
    assertDefined("#define U \"_\"\n#define L U CS_ACTION_PREFIX \\\n \"move\"\n", "L", OTHER_SYSTEM, NULL);
    assertDefined("#define L \"csAction_move\"\n", "L", NULL, OTHER_SYSTEM);
    assertDefined("#define UU \"x\"\n", label, NULL, NULL);
    assertDefined("#define U /* one */ \"\"\n", label, NULL, OTHER_SYSTEM);
    assertDefined("#define U/**/\"\"\n", label, NULL, OTHER_SYSTEM);
    assertDefined("#define A \"_\"\n#define B A\n", "A B \"csAction_move\"", "old form", "old form");
    assertDefined("#define A \"_\"\n#define B A\n", "B A \"csAction_move\"", "old form", "old form");
    assertDefined("#define A \"\"\n#define B A\n", "A B \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertDefined("#define A \"\"\n#define B A\n", "B A \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertDefined("#define U U \"_\"\n#define U\n", label, NULL, NULL);
    assertDefined("", "U V \"Action_move\"", "old form", "old form");
    assertDefined("#define U V \"cs\"\n", "U \"Action_move\"", "old form", "old form");

    assertDefined("#define U TEXT(_)\n", label, NULL, NULL);
    assertDefined("#define U __USER_LABEL_PREFIX__\n", label, NULL, NULL);
    assertDefined("#define U U\n", label, NULL, NULL);
    assertDefined("#define U V V\n#define V U U\n", label, NULL, NULL);
    assertDefined("#define U(x) \"x\"\n", label, NULL, NULL);
    assertDefined("#ifdef __linux__\n#define U \"\"\n#else\n#define U TEXT(__USER_LABEL_PREFIX__)\n#endif\n", label, NULL, NULL);
    assertDefined("#define U \"x\"\n#define V U\n#define V TEXT(_)\n", "V \"_csAction_move\"", OTHER_SYSTEM, NULL);
    assertDefined("#define A B\n#define B C\n#define C D\n#define D E\n#define E F\n#define F G\n#define G H\n#define H I\n#define I J\n#define J \"_\"\n", "A \"csAction_move\"", OTHER_SYSTEM, NULL);
    assertDefined("#ifdef A\n#define U \"x\"\n#else\n#define U V\n#endif\n", label, NULL, NULL);
    assertDefined("#define P TEXT(cs)\n", "P \"Action_move\"", "old form", "old form");

    assertDefined("#define U \"_\"\n", "U \"move\"", "old form", "old form");
    assertUnchanged("linux", "--convert", 4);
    assertUnchanged("macos", "--convert", 4);
}

/**
 * Names that are defined several times by one another, or by themselves, are answered at once: each value is worked out once.
 */
static void testManyDefinitions(void) {
    char definitions[2048] = "";
    char header[2560];

    for (int i = 0; i < 10; i++) {
        size_t length = strlen(definitions);
        snprintf(definitions + length, sizeof(definitions) - length, "#define U%d U%d U%d \"\"\n#define U%d \"\" U%d U%d\n#define U%d U%d U%d U%d\n#define U U U \"\"\n", i, i + 1, i + 1, i, i + 1,
                 i + 1, i, i + 1, i + 1, i);
    }

    snprintf(header, sizeof(header), "%s#define U10 \"\"\nvoid move(void) asm(U0 \"csAction_move\" U);\n" OTHERS_DECLARED, definitions);
    putRobot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, runCommand("ulimit -t 5; '" CS_TOOL_PATH "' --check --system linux machine.json"));
    TEST_ASSERT_EQUAL_INT(1, runCommand("ulimit -t 5; '" CS_TOOL_PATH "' --check --system macos machine.json"));
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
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
static void testHugeLabel(void) {
    static char header[300000];

    putRobot(false, "", "void move(void) {}\n" OTHERS_DEFINED);
    strcpy(header, "void move(void) asm(");
    repeat(header, "(", 100000);
    strcat(header, "\"_csAction_move\"");
    repeat(header, ")", 100000);
    strcat(header, ");\n" OTHERS_DECLARED);
    putFile("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, runCommand(LIMITS "'" CS_TOOL_PATH "' --check --system macos machine.json"));

    strcpy(header, "#define U0 \"_\"\n#define V0 \"\"\n");
    repeat(header, "#define V%2$d V%1$d\n", 300);
    strcat(header, "void move(void) asm(U0 ");
    repeat(header, "V%d ", 300);
    strcat(header, "\"csAction_move\");\n" OTHERS_DECLARED);
    putFile("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, runCommand(LIMITS "'" CS_TOOL_PATH "' --check --system macos machine.json"));
}

/**
 * A name can be defined in any file that is read: the source, or one of the key sources.
 */
static void testDefinedElsewhere(void) {
    const char* header = "#include \"system.h\"\nvoid move(void) asm(U \"csAction_move\");\n" OTHERS_DECLARED;

    putRobot(false, header, "void move(void) {}\n" OTHERS_DEFINED);
    putFile("system.h", "#define U \"_\"\n");
    TEST_ASSERT_EQUAL_INT(0, runFor("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--check"));

    putFile("machine.json",
            "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"sources\": [\"system.h\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
            "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}");
    assertUnchanged("linux", "--check", 1);
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
    assertUnchanged("linux", "--convert", 1);
    assertUnchanged("macos", "--check", 0);

    putRobot(false, OTHERS_DECLARED, "#define U \"_\"\nvoid move(void) asm(U \"csAction_move\");\nvoid move(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--check"));
}

/**
 * A label that joins to nothing, by a name too, is not a label. In a namespace, a function of extern "C" stays when its label is unknown.
 */
static void testEmptyLabel(void) {
    const char* const labels[] = {"asm(\"\")", "asm(U)", "asm(V U)"};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "#define U \"\"\n#define V U\nvoid csAction_move(void) %s;\n" OTHERS_DECLARED, labels[i]);
        putRobot(false, text, OTHERS_DEFINED);
        assertReasons("declared but not defined", "declared but not defined");
    }

    putRobot(true, "#include \"system.h\"\nnamespace robot {\nextern \"C\" void move() asm(SYMBOL);\n}\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assertReasons("old form", "old form");
}

/**
 * In a namespace, only a function whose label is known counts.
 */
static void testNamespaceLabel(void) {
    putRobot(true, "namespace robot {\nvoid move() asm(LABEL);\n}\n" OTHERS_DECLARED, OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    assertFile("output", "move\tmissing\n");

    putRobot(true, "#define LABEL \"csAction_move\"\nnamespace robot {\nvoid move() asm(LABEL);\n}\n" OTHERS_DECLARED, "namespace robot {\nvoid move() {}\n}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, runFor("linux", "--check"));
}

/**
 * A label in parts on another function says nothing of the action move, unless it holds its whole symbol.
 */
static void testOtherSplitLabel(void) {
    putRobot(false, "void remove_(void) asm(PREFIX \"e\");\nvoid turn(void) asm(PREFIX \"n\" SUFFIX);\n" OTHERS_DECLARED, OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    assertFile("output", "move\tmissing\n");

    putRobot(false, "void go(void) asm(UNDERSCORE \"csAction_move\");\n" OTHERS_DECLARED, "void go(void) {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, runFor("linux", "--check"));
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--check"));
}

/**
 * A right symbol is enough when the program also has another label, as the compilers do not agree on such code.
 */
static void testRightAndOther(void) {
    const char* const labels[] = {"move", "csAction_turn", "csAction_move", "_csAction_move"};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        for (int system = 0; system < 2; system++) {
            snprintf(text, sizeof(text), "void move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
            putRobot(false, text, "CS_ACTION(move) {}\n" OTHERS_DEFINED);
            assertUnchanged(systems[system], "--check", 0);

            snprintf(text, sizeof(text), "void move(void) asm(\"%s\");\nvoid move(void) {}\n" OTHERS_DEFINED, labels[i]);
            putRobot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, text);
            assertUnchanged(systems[system], "--check", 0);
        }
    }
}

/**
 * A function that the header and the source call by two names has one symbol: it is found, and nothing is created.
 */
static void testTwoNames(void) {
    const char* const headers[] = {"CS_ACTION(move);\n", "void move(void) asm(\"_csAction_move\");\n", "CS_ACTION(move);\nvoid go(void) asm(\"_csAction_move\");\n"};
    const char* const sources[] = {"void csAction_move(void) {}\n", "void csAction_move(void) {}\n", "void go(void) {}\n"};
    char text[512];

    for (size_t i = 0; i < sizeof(headers) / sizeof(headers[0]); i++) {
        snprintf(text, sizeof(text), "%s" OTHERS_DECLARED, headers[i]);
        putRobot(false, text, "");
        snprintf(text, sizeof(text), "#include \"robot.h\"\n%s" OTHERS_DEFINED, sources[i]);
        putFile("robot.c", text);
        assertUnchanged("macos", "--check", 0);
        assertUnchanged("macos", "", 0);
        assertFile("output", "nothing to create\n");
    }

    putRobot(false, "void csAction_move(void);\n" OTHERS_DECLARED, "CS_ACTION(move) {}\n" OTHERS_DEFINED);
    assertUnchanged("linux", "--check", 0);
    assertUnchanged("linux", "", 0);

    putRobot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nextern \"C\" void csAction_move();\n}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    assertFile("output", "move\tmissing\n");

    putRobot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "void csAction_move() {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--check"));
    assertFile("output", "move\tmissing\n");

    putRobot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "CS_ACTION(move);\nvoid go(void) asm(\"csAction_move\");\nvoid go(void) {}\n" OTHERS_DEFINED);
    assertReasons(NULL, "declared but not defined");
}

/**
 * The second name can be in a namespace, with its definition, which has no label of its own. Without a definition the function is missing.
 */
static void testNameInNamespace(void) {
    putRobot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_csAction_move\");\nvoid go() {}\n}\n" OTHERS_DEFINED);
    assertReasons(OTHER_SYSTEM, NULL);
    assertUnchanged("macos", "", 0);
    putRobot(true, "CS_ACTION(move);\nnamespace robot {\nvoid go() asm(\"_csAction_move\");\n}\n" OTHERS_DECLARED, "namespace robot {\nvoid go() {}\n}\n" OTHERS_DEFINED);
    assertReasons(OTHER_SYSTEM, NULL);
    putRobot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_csAction_move\");\nvoid other() {}\n}\n" OTHERS_DEFINED);
    assertReasons("missing", "missing");
    putRobot(true, "CS_ACTION(move);\n" OTHERS_DECLARED, "namespace robot {\nvoid go() asm(\"_csAction_move\");\nvoid go();\n}\n" OTHERS_DEFINED);
    assertReasons("missing", "missing");
}

/**
 * A label takes the symbol away from the files that see it: the source itself, or by another header that was read.
 */
static void testLabelSeen(void) {
    const char* const labels[] = {"other_move", "_csAction_move"};
    const char* const reasons[][2] = {{"missing", "missing"}, {OTHER_SYSTEM, NULL}};
    char text[512];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "CS_ACTION(move);\nvoid csAction_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
        putListed(text, "#include \"middle.h\"\nvoid csAction_move(void) {}\n" OTHERS_DEFINED, "middle.h", "#include \"robot.h\"\n");
        assertReasons(reasons[i][0], reasons[i][1]);
    }

    putRobot(false, "void csAction_move(void) asm(\"\\137csAction_move\");\n" OTHERS_DECLARED, OTHERS_DEFINED);
    assertReasons("missing", "missing");

    putRobot(false, "CS_ACTION(move);\nvoid csAction_move(void);\n" OTHERS_DECLARED, "");
    putFile("robot.c", "#include <corstate/corstate.h>\nvoid csAction_move(void) asm(\"other_move\");\nvoid csAction_move(void) {}\n" OTHERS_DEFINED);
    assertReasons("missing", "missing");
    TEST_ASSERT_EQUAL_INT(0, runFor("linux", ""));
    assertContains("robot.c", "CS_ACTION(move) {}\n");

    putRobot(false, "void csAction_move(void);\n" OTHERS_DECLARED, "void csAction_move(void) asm(\"csAction_move\");\nvoid csAction_move(void) {}\n" OTHERS_DEFINED);
    assertReasons(NULL, OTHER_SYSTEM);
}

/**
 * The label of an earlier declaration counts for the name of the symbol too: the definition after it has the symbol of the label.
 */
static void testRenamedSymbol(void) {
    const char* const labels[] = {"csAction_move", "_csAction_move", "_wrong_move"};
    const char* const reasons[][2] = {{NULL, OTHER_SYSTEM}, {OTHER_SYSTEM, NULL}, {"missing", "missing"}};
    char text[512];
    char answer[128];

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        for (int system = 0; system < 2; system++) {
            const char* reason = reasons[i][system];
            snprintf(answer, sizeof(answer), "%s%s%s", reason != NULL ? "move\t" : "", reason != NULL ? reason : "", reason != NULL ? "\n" : "");
            snprintf(text, sizeof(text), "void csAction_move(void) asm(\"%s\");\nvoid csAction_move(void) {}\n" OTHERS_DEFINED, labels[i]);
            putRobot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, text);
            assertUnchanged(systems[system], "--check", reason != NULL ? 1 : 0);
            assertFile("output", answer);
            if (i < 2) {
                assertUnchanged(systems[system], "", reason != NULL ? 1 : 0);
                snprintf(text, sizeof(text), "void csAction_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
                putRobot(false, text, "void csAction_move(void) {}\n" OTHERS_DEFINED);
                assertUnchanged(systems[system], "--check", reason != NULL ? 1 : 0);
                assertFile("output", answer);
            }
        }
    }

    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); i++) {
        snprintf(text, sizeof(text), "CS_ACTION(move);\nvoid csAction_move(void) asm(\"%s\");\n" OTHERS_DECLARED, labels[i]);
        putRobot(false, text, "");
        putFile("robot.c", "#include <corstate/corstate.h>\nvoid csAction_move(void) {}\n" OTHERS_DEFINED);
        assertUnchanged("linux", "--check", 0);
        assertUnchanged("macos", "--check", 0);
    }

    putRobot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "void go(void) asm(\"csAction_move\");\nvoid go(void) {}\n" OTHERS_DEFINED);
    assertUnchanged("macos", "", 1);
    assertContains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM);
    putRobot(false, "CS_ACTION(move);\n" OTHERS_DECLARED, "void go(void) asm(\"csAction_move\");\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--check"));
    assertFile("output", "move\tmissing\n");
}

/**
 * The definition of csAction_move has the right symbol when one of its labels is right, and another one when it has the macro of this name or when a
 * label is only in the header, which the source may include by a file that is not read.
 */
static void testOtherDeclarations(void) {
    putListed(OTHERS_DECLARED, "#include \"robot.h\"\n#include \"other.c\"\nvoid csAction_move(void) {}\n" OTHERS_DEFINED, "other.c",
              "#ifdef __APPLE__\nvoid csAction_move(void) asm(\"_csAction_move\");\n#else\nvoid csAction_move(void) asm(\"csAction_move\");\n#endif\n");
    assertReasons(NULL, NULL);

    putRobot(false, "CS_ACTION(move);\nCS_ACTION(csAction_move);\n" OTHERS_DECLARED, "void csAction_move(void) {}\n" OTHERS_DEFINED);
    assertReasons("missing", "missing");

    putRobot(true, "CS_ACTION(move);\nextern \"C\" void csAction_move() asm(\"other_move\");\nextern \"C\" void csAction_move();\n" OTHERS_DECLARED, "");
    putFile("robot.cpp", "#include \"middle.hpp\"\nvoid csAction_move() {}\n" OTHERS_DEFINED);
    assertReasons("missing", "missing");
}

/**
 * The label of the other system counts when a declaration without a label comes before it, in the header or in the source.
 */
static void testPlainFirst(void) {
    putRobot(true, "#include <corstate/corstate.h>\nvoid move();\n" OTHERS_DECLARED, "void move() asm(\"csAction_move\");\nvoid move() {}\n" OTHERS_DEFINED);
    assertUnchanged("macos", "--check", 1);
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
    assertUnchanged("macos", "--convert", 1);

    putRobot(true, "#include <corstate/corstate.h>\nvoid move();\nvoid move() asm(\"csAction_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
    assertUnchanged("macos", "--check", 1);
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
    assertUnchanged("macos", "--convert", 1);
}

/**
 * The usage example of the tests, which has a label for each system, is right for both.
 */
static void testUsage(void) {
    const char* const commands[] = {"--check --system linux robot_hand.json", "--check --system macos robot_hand.json"};

    TEST_ASSERT_EQUAL_INT(0, runCommand("cp '" CS_TEST_SOURCE_DIR "/usage/robotMachine.hpp' '" CS_TEST_SOURCE_DIR "/usage/robotMachine.cpp' '" CS_TEST_SOURCE_DIR "/data/robot_hand.json' ."));

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        TEST_ASSERT_EQUAL_INT(0, runTool(commands[i]));
        assertFile("output", "");
    }
}

/**
 * The definition that the source labels for the other system is told so, even when the header has the right label and is not included.
 */
static void testLabelInSource(void) {
    putMachine("robot.h", "robot.c", "move", "csStart", "csStop");
    putFile("robot.h", "void move(void) asm(\"_csAction_move\");\n");
    putFile("robot.c", "void move(void) asm(\"csAction_move\");\nvoid move(void) {}\nint csEvaluation_csStart(void) { return 1; }\nint csEvaluation_csStop(void) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--check"));
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
    assertUnchanged("macos", "--convert", 1);

    putRobot(true, "void move() asm(\"_csAction_move\");\n" OTHERS_DECLARED, "");
    putFile("robot.cpp", "#include \"other.hpp\"\nvoid move() asm(\"csAction_move\");\nvoid move() {}\n" OTHERS_DEFINED);
    assertUnchanged("macos", "--check", 1);
    assertFile("output", "move\t" OTHER_SYSTEM "\n");

    putListed("void move(void) asm(\"_csAction_move\");\n" OTHERS_DECLARED,
              "#include <corstate/corstate.h>\n#include \"other.c\"\nvoid move(void) asm(\"csAction_move\");\nvoid move(void) {}\n" OTHERS_DEFINED, "other.c", "int unused;\n");
    assertReasons(NULL, OTHER_SYSTEM);
    putListed("", "#include \"listed.h\"\nvoid move(void) asm(\"csAction_move\");\nvoid move(void) {}\n" OTHERS_DEFINED, "listed.h", "void move(void) asm(\"_csAction_move\");\n" OTHERS_DECLARED);
    assertReasons(NULL, NULL);
}

/**
 * On macOS the function _move with the label "_move" is the old form of _move, and says nothing of move.
 */
static void testUnderscoredName(void) {
    putMachine("robot.h", "robot.c", "move", "_move", "stop");
    putFile("robot.h", "void move(void) asm(\"_move\");\nint _move(void) asm(\"_move\");\nCS_EVALUATION(stop);\n");
    putFile("robot.c", "#include \"robot.h\"\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--convert"));
    assertContains("robot.h", "CS_ACTION(move);\nCS_EVALUATION(_move);\n");

    putFile("robot.h", "int _move(void) asm(\"_move\");\nCS_EVALUATION(stop);\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--check"));
    assertFile("output", "move\tmissing\n_move\told form\n");

    putRobot(false, "void other(void) asm(\"_move\");\n" OTHERS_DECLARED, "void other(void) {}\n" OTHERS_DEFINED);
    assertUnchanged("macos", "--check", 1);
    assertFile("output", "move\told form\n");
    assertUnchanged("macos", "", 1);
    assertUnchanged("macos", "--convert", 4);
    assertContains("errors", "robot.h:1: move cannot be converted, because of \"other\"");
    assertUnchanged("linux", "--check", 1);
    assertFile("output", "move\tmissing\n");
}

/**
 * The functions in the old form are converted next to one that has the label of the other system, which stays. One that cannot be
 * converted leaves every file as it was.
 */
static void testMixedConversion(void) {
    const char* source = "void move() {}\nint start() { return 1; }\nint stop() { return 1; }\n";

    putRobot(true, "#include <corstate/corstate.h>\nvoid move() asm(\"csAction_move\");\nint start() asm(\"_start\");\nint stop() asm(\"stop\");\n", source);
    TEST_ASSERT_EQUAL_INT(1, runFor("macos", "--convert"));
    assertFile("robot.hpp", "#include <corstate/corstate.h>\nvoid move() asm(\"csAction_move\");\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    assertFile("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    assertFile("errors", "generateStateMachine: move is left to you, and the machine will not load: " OTHER_SYSTEM "\n");

    putRobot(true, "void move() asm(\"_move\");\nint start() asm(\"csAction_start\");\nint stop();\n", source);
    assertUnchanged("macos", "--convert", 4);
    assertContains("errors", "robot.hpp:2: start cannot be converted, because of \"\"csAction_start\"\"");

    putRobot(false, "void elsewhere(void) asm(\"_csAction_move\");\nvoid move(void);\n" OTHERS_DECLARED, "void move(void) {}\n" OTHERS_DEFINED);
    assertUnchanged("linux", "--convert", 1);
    assertContains("errors", "move is left to you, and the machine will not load: " OTHER_SYSTEM);
}

/**
 * The files of the key sources follow the same rule, and the message names them.
 */
static void testListedFile(void) {
    putFile("machine.json",
            "{\"SM\": {\"path\": [\"robot.hpp\", \"robot.cpp\"], \"sources\": [\"camera.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
            "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}}}}}");
    putFile("robot.hpp", OTHERS_DECLARED);
    putFile("robot.cpp", "#include \"robot.hpp\"\n" OTHERS_DEFINED);
    putFile("camera.c", "void move(void) asm(\"_csAction_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--check"));
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--convert"));
    assertFile("camera.c", "void move(void) asm(\"_csAction_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(1, runFor("linux", "--check"));
    assertFile("output", "move\t" OTHER_SYSTEM "\n");
    assertContains("errors", "move: " OTHER_SYSTEM " in camera.c\n");
    assertUnchanged("linux", "", 1);

    putFile("camera.c", "void move(void) asm(\"_move\");\nvoid move(void) {}\n");
    TEST_ASSERT_EQUAL_INT(0, runFor("macos", "--convert"));
    assertFile("output", "converted camera.c: move, move\n");
    assertFile("camera.c", "#include <corstate/corstate.h>\n\nCS_ACTION(move);\nCS_ACTION(move) {}\n");
}

/**
 * The conversion looks at each declaration by itself: a plain one that has another reason is refused too, and nothing changes.
 */
static void testOtherReasons(void) {
    putRobot(false, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", "static void move(void) {}\nint start(void);\nint stop(void) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "move\tstatic\nstart\tdeclared but not defined\n");
    assertUnchanged(HOST_SYSTEM, "--convert", 4);
    assertContains("errors", "robot.c:2: move cannot be converted, because of \"static\"");
}

/**
 * Without the option, the system is the one of the tests.
 */
static void testDefault(void) {
    putRobot(true, "void move() asm(\"" HOST_UNDERSCORE "csAction_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runFor(HOST_SYSTEM, "--check"));
    TEST_ASSERT_EQUAL_INT(1, runFor(FOREIGN_SYSTEM, "--check"));
}

/**
 * The option goes anywhere among the others, and wants one of two values.
 */
static void testOption(void) {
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

    putRobot(true, "void move() asm(\"_csAction_move\");\n" OTHERS_DECLARED, "void move() {}\n" OTHERS_DEFINED);

    for (size_t i = 0; i < sizeof(right) / sizeof(right[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, runTool(right[i]), right[i]);
    }
    for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(2, runTool(wrong[i]), wrong[i]);
        assertContains("errors", "--system linux|macos");
        assertFile("output", "");
    }
}

/**
 * Run the tests of the option --system.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testLabels);
    RUN_TEST(testEvaluation);
    RUN_TEST(testNoLabel);
    RUN_TEST(testCreation);
    RUN_TEST(testBothLabels);
    RUN_TEST(testSplitLabel);
    RUN_TEST(testLabelPerBranch);
    RUN_TEST(testCallsAndConditions);
    RUN_TEST(testConversionBesideCall);
    RUN_TEST(testDefinedNames);
    RUN_TEST(testManyDefinitions);
    RUN_TEST(testHugeLabel);
    RUN_TEST(testDefinedElsewhere);
    RUN_TEST(testEmptyLabel);
    RUN_TEST(testNamespaceLabel);
    RUN_TEST(testOtherSplitLabel);
    RUN_TEST(testRightAndOther);
    RUN_TEST(testTwoNames);
    RUN_TEST(testNameInNamespace);
    RUN_TEST(testLabelSeen);
    RUN_TEST(testRenamedSymbol);
    RUN_TEST(testOtherDeclarations);
    RUN_TEST(testPlainFirst);
    RUN_TEST(testUsage);
    RUN_TEST(testLabelInSource);
    RUN_TEST(testUnderscoredName);
    RUN_TEST(testMixedConversion);
    RUN_TEST(testListedFile);
    RUN_TEST(testOtherReasons);
    RUN_TEST(testDefault);
    RUN_TEST(testOption);

    return UNITY_END();
}
