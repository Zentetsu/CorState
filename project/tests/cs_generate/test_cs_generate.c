/*
 * File: test_generateStateMachine.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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
#include <unistd.h>

#include "generateStateMachine/toolRunner.h"
#include "unity.h"

/* The header of a robot, as its owner writes it, with other code before, between and after the sections. */
#define OWNER_START                        \
    "#ifndef STATEMACHINE_HPP\n"           \
    "#define STATEMACHINE_HPP\n"           \
    "\n"                                   \
    "#include <corstate/corstate.h>\n"     \
    "#include <iostream>\n"                \
    "\n"                                   \
    "class Camera;   // kept   as it is\n" \
    "\n"                                   \
    "/* VARIABLE DEFINITION */\n"          \
    "extern std::string config_path;\n"    \
    "\n"                                   \
    "/* STATE DEFINITION */\n"             \
    "CS_ACTION(readConfig);\n"
#define OWNER_MIDDLE                \
    "\n"                            \
    "/* TRANSITION DEFINITION */\n" \
    "CS_EVALUATION(in);\n"          \
    "\n"                            \
    "int helper(int value); // not in the machine\n"
#define OWNER_END "\n#endif\n"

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
 * Bug of version 1: with a path without folder, one byte too many was written. The sanitizers of a Debug build see it.
 */
static void testPathWithoutFolder(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertContains("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n");
}

/**
 * Bug of version 1: a name was found in any longer one, in a comment or in a string.
 */
static void testLooseNames(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\n#endif\n");
    putFile("robot.c", "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertFile("robot.h",
               "#ifndef ROBOT_H\n#define ROBOT_H\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\nCS_ACTION(move);\n\n"
               "/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
    assertFile("robot.c",
               "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\nCS_ACTION(move) {}\n\n"
               "/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 1; }\n\nCS_EVALUATION(stop) { return 0; }\n");
}

/**
 * Bug of version 1: lines were cut at 255 characters, so a name after the cut or across it was lost.
 */
static void testLongLine(void) {
    char header[4096];

    putMachine("robot.h", "robot.c", "move", "start", "stop");
    snprintf(header, sizeof(header), "#ifndef ROBOT_H\n#define ROBOT_H\nint a%0241d; CS_ACTION(move); CS_EVALUATION(start); /* %0600d */ CS_EVALUATION(stop);\n#endif\n", 1, 2);
    putFile("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertFile("robot.h", header);
}

/**
 * Bug of version 1: exactly one transition named in and one named out were needed, against D3.
 */
static void testFinalTransitions(void) {
    const char* start =
        "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
        "\"begin\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}";
    const char* finals =
        ", \"end1\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}"
        ", \"end2\": {\"id\": 2, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}";
    char text[2048];

    snprintf(text, sizeof(text), "%s}, \"Variable\": {}}}}", start);
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertContains("robot.c", "CS_EVALUATION(start) {");

    snprintf(text, sizeof(text), "%s%s}, \"Variable\": {}}}}", start, finals);
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertContains("robot.c", "CS_EVALUATION(stop) { return 0; }\n");
}

/**
 * The C form of new files.
 */
static void testNewC(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h",
               "#ifndef ROBOT_H\n#define ROBOT_H\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION "
               "*/\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
    assertFile("robot.c",
               "#include \"robot.h\"\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    assertFile("output", "created robot.h: move, start, stop\ncreated robot.c: move, start, stop\n");
    assertFile("errors", "");
}

/**
 * The C++ form of new files, for any C++ header or source.
 */
static void testNewCpp(void) {
    const char* const headers[] = {"r.hpp", "r.hh", "r.hxx", "r.h", "r.h", "r.h"};
    const char* const sources[] = {"r.c", "r.c", "r.c", "r.cpp", "r.cc", "r.cxx"};

    for (int i = 0; i < 6; i++) {
        putMachine(headers[i], sources[i], "move", "start", "stop");
        TEST_ASSERT_EQUAL_INT(0, runCommand("rm -f r.*"));
        TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
        assertContains(headers[i],
                       "\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
        assertContains(sources[i], "\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    }
}

/**
 * The header of the owner is completed in each section, and every line it had stays the same, in the same order.
 */
static void testOwnerHeader(void) {
    putMachine("StateMachine.hpp", "StateMachine.cpp", "initCamera", "in", "validConfig");
    putFile("StateMachine.hpp", OWNER_START OWNER_MIDDLE OWNER_END);
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("StateMachine.hpp", OWNER_START "\nCS_ACTION(initCamera);\n" OWNER_MIDDLE "\nCS_EVALUATION(validConfig);\n" OWNER_END);
    assertContains("output", "completed StateMachine.hpp: initCamera, validConfig\ncreated StateMachine.cpp: initCamera, in, validConfig\n");
}

/**
 * Running the command again changes nothing, not even the date of the files.
 */
static void testIdempotence(void) {
    putMachine("StateMachine.hpp", "StateMachine.cpp", "initCamera", "in", "validConfig");
    putFile("StateMachine.hpp", OWNER_START OWNER_MIDDLE OWNER_END);
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runCommand("ls -i S* > before; cat S* > text"));
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("output", "nothing to create\n");
    TEST_ASSERT_EQUAL_INT(0, runCommand("ls -i S* | cmp - before && cat S* | cmp - text"));
}

/**
 * Without the comments of the sections, the header is completed before its #endif, outside of the block extern "C", and the
 * source at its end.
 */
static void testNoSections(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile(
        "robot.h",
        "#ifndef ROBOT_H\n#define ROBOT_H\n#include \"corstate/corstate.h\"\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nCS_EVALUATION(start);\n#ifdef __cplusplus\n}\n#endif\n#endif // ROBOT_H\n");
    putFile("robot.c", "#include <stdio.h>\n#include \"robot.h\"\nCS_EVALUATION(start)\n{\n    return 1;\n}");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h",
               "#ifndef ROBOT_H\n#define ROBOT_H\n#include \"corstate/corstate.h\"\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nCS_EVALUATION(start);\n#ifdef __cplusplus\n}\n#endif\n\n"
               "/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop);\n\n#endif // ROBOT_H\n");
    assertFile("robot.c",
               "#include <stdio.h>\n#include \"robot.h\"\nCS_EVALUATION(start)\n{\n    return 1;\n}\n\n"
               "/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop) { return 0; }\n");
}

/**
 * An existing source gets the #include of the header when it lacks it, before its functions.
 */
static void testMissingInclude(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\n#include \"robot.hpp\"\n\nCS_EVALUATION(start) { return 1; }\n");
}

/**
 * The header is included by its path from the source, and the folders must exist.
 */
static void testFolders(void) {
    putMachine("include/robot/robot.h", "./src/robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(4, runTool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir -p include/robot src"));
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("src/robot.c", "#include \"../include/robot/robot.h\"\n");
}

/**
 * The paths start from the current folder, not from the one of the machine file.
 */
static void testCurrentFolder(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir machines && mv machine.json machines"));
    TEST_ASSERT_EQUAL_INT(0, runTool("machines/machine.json"));
    TEST_ASSERT_NOT_NULL(getFile("robot.h"));
    TEST_ASSERT_NULL(getFile("machines/robot.h"));
}

/**
 * A function that the source already defines gets a declaration when the header has none, except in extern "C": the compiler
 * would refuse a declaration that is not.
 */
static void testDefinedInSource(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.cpp", "#include \"robot.hpp\"\n\nextern \"C\" CS_ACTION(move) {}\n\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "stop\tmissing\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("output", "created robot.hpp: start, stop\ncompleted robot.cpp: stop\n");
    TEST_ASSERT_NULL(strstr(getFile("robot.hpp"), "move"));
}

/**
 * Only the file that uses the macros first includes the library: the header, or a source whose header is complete by hand.
 */
static void testLibraryInclude(void) {
    const char* header =
        "void move(void) asm(\"" HOST_UNDERSCORE "csAction_move\");\nint start(void) asm(\"" HOST_UNDERSCORE "csEvaluation_start\");\nint stop(void) asm(\"" HOST_UNDERSCORE "csEvaluation_stop\");\n";

    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.h", "#include <corstate/corstate.h>\n");
    TEST_ASSERT_NULL(strstr(getFile("robot.c"), "corstate.h"));

    putFile("robot.h", header);
    putFile("robot.c", "");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h", header);
    assertContains("robot.c", "#include \"robot.h\"\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n");

    putFile("robot.c", "");
    putFile("robot.h", "#include \"all.h\"\nCS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.c", "#include \"robot.h\"\n#include <corstate/corstate.h>\n");
}

/**
 * Check two files: each function that the library would not find is listed with its reason, and creating the missing ones
 * leaves them as they are and gives the same exit code.
 * @param isCpp Whether the files are in C++.
 * @param header The content of the header.
 * @param source The content of the source.
 * @param output What the check prints, or an empty text when every function will be found.
 */
static void assertCheck(bool isCpp, const char* header, const char* source, const char* output) {
    const char* headerName = isCpp ? "robot.hpp" : "robot.h";
    const char* sourceName = isCpp ? "robot.cpp" : "robot.c";
    int code = *output != '\0' ? 1 : 0;

    putMachine(headerName, sourceName, "move", "start", "stop");
    putFile(headerName, header);
    putFile(sourceName, source);
    TEST_ASSERT_EQUAL_INT_MESSAGE(code, runTool("--check machine.json"), getFile("output"));
    assertFile("output", output);

    TEST_ASSERT_EQUAL_INT(code, runTool("machine.json"));
    TEST_ASSERT_EQUAL_INT(code, strstr(getFile("errors"), "will not load") != NULL);

    if (strstr(output, "missing") == NULL) {
        assertFile("output", "nothing to create\n");
        assertFile(headerName, header);
        assertFile(sourceName, source);
    }
}

/**
 * Each reason in C++, on functions that the tool leaves to the user.
 */
static void testReasonsCpp(void) {
    assertCheck(true, "void csAction_move();\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", "#include \"robot.hpp\"\nvoid csAction_move() {}\nstatic CS_EVALUATION(start) { return 1; }\n",
                "move\tneeds extern \"C\" or an asm label\nstart\tstatic\nstop\tmissing\n");
    assertCheck(true, "inline CS_ACTION(move) {}\nCS_EVALUATION(start);\nstatic inline CS_EVALUATION(stop) { return 1; }\n", "#include \"robot.hpp\"\nCS_EVALUATION(start);\n",
                "move\tinline\nstart\tdeclared but not defined\nstop\tstatic\n");
    assertCheck(true, "CS_EVALUATION(move);\nCS_EVALUATION(start);\nCS_ACTION(stop);\n", "#include \"robot.hpp\"\nCS_EVALUATION(move) { return 1; }\nCS_EVALUATION(start) { return 1; }\n",
                "move\twrong macro\nstop\twrong macro\n");
}

/**
 * Each reason in C, where the macros make a function exist even when it is inline.
 */
static void testReasonsC(void) {
    assertCheck(false, "CS_ACTION(move);\nCS_EVALUATION(stop);\n", "#include \"robot.h\"\nCS_ACTION(move);\nstatic CS_EVALUATION(start) { return 1; }\ninline CS_EVALUATION(stop) { return 1; }\n",
                "move\tdeclared but not defined\nstart\tstatic\n");
    assertCheck(false, "inline void csAction_move(void) {}\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n",
                "#include \"robot.h\"\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n", "move\tinline\n");
}

/**
 * A function under its plain name only, in any of the forms used before the macros, is told and never created twice.
 */
static void testOldForms(void) {
    const char* all = "move\told form\nstart\told form\nstop\told form\n";

    assertCheck(true, "void move() asm(\"move\");\nextern \"C\" int start();\nextern \"C\" {\nint stop();\n}\n",
                "#include \"robot.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n", all);
    assertContains("errors", "move is left to you, and the machine will not load: old form, see --convert\n");
    assertCheck(false, "void move(void);\n", "int start(void) { return 1; }\nstatic int stop(void) { return 1; }\n", all);
    assertCheck(true, "void moveRobot() asm(\"move\");\nEXPORT int start();\n#ifdef ROBOT\nint stop();\n#endif\n", "", all);
}

/**
 * What has the right symbol is accepted, with the macros or by hand, in the header or in the source.
 */
static void testNoFalseAlarm(void) {
    const char* source = "#include \"robot.hpp\"\nCS_ACTION(move) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n";
    const char* plain = "#include \"robot.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n";

    assertCheck(true, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", source, "");
    assertCheck(true, "extern \"C\" CS_ACTION(move);\nextern \"C\" {\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n}\n", source, "");
    assertCheck(true, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", plain, "");
    assertCheck(true,
                "void move() asm(\"" HOST_UNDERSCORE "csAction_move\");\nint start() asm(\"" HOST_UNDERSCORE "csEvaluation_start\");\nint stop() __asm__(\"" HOST_UNDERSCORE "csEvaluation_stop\");\n",
                plain, "");
    assertCheck(true, "namespace robot {\nCS_ACTION(move);\n}\nextern \"C\" int csEvaluation_start();\nint myStop() asm(\"" HOST_UNDERSCORE "csEvaluation_stop\");\n",
                "#include \"robot.hpp\"\nnamespace robot {\nCS_ACTION(move) {}\n}\nint csEvaluation_start() { return 1; }\nint myStop() { return 1; }\n", "");
    assertCheck(true, "EXPORT void csAction_move();\nBEGIN_C\nint csEvaluation_start();\nint csEvaluation_stop();\nEND_C\n",
                "#include \"robot.hpp\"\nvoid csAction_move() {}\nint csEvaluation_start() { return 1; }\nint csEvaluation_stop() { return 1; }\n", "");
    assertCheck(false, "void csAction_move(void);\nint csEvaluation_start(void);\nCS_EVALUATION(stop);\n",
                "#include \"robot.h\"\nvoid csAction_move(void) {}\nint csEvaluation_start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n", "");
}

/**
 * A plain definition has the symbol of the header only if the source includes it. A macro in the source needs nothing.
 */
static void testHeaderNotIncluded(void) {
    const char* header = "CS_ACTION(move);\nCS_EVALUATION(start);\nint myStop() asm(\"" HOST_UNDERSCORE "csEvaluation_stop\");\n";

    assertCheck(true, header, "CS_ACTION(move) {}\nint start() { return 1; }\nint myStop() { return 1; }\n", "start\told form\nstop\tneeds extern \"C\" or an asm label\n");
    assertCheck(true, header, "#include \"all.hpp\"\nvoid move() {}\nint start() { return 1; }\nint myStop() { return 1; }\n", "");
}

/**
 * The missing functions are created even when others are left to the user, who is told in both modes.
 */
static void testRemaining(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.hpp", "void move();\nCS_EVALUATION(start);\n");
    putFile("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "move\told form\nstart\tmissing\nstop\tmissing\n");

    TEST_ASSERT_EQUAL_INT(1, runTool("machine.json"));
    assertContains("robot.cpp", "CS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    assertContains("errors", "move is left to you, and the machine will not load: old form, see --convert\n");
    TEST_ASSERT_NULL(strstr(getFile("errors"), "start"));
}

/**
 * A function that the header defines is not defined again in the source.
 */
static void testDefinedInHeader(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\nstatic inline CS_ACTION(move) {}\n#endif\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("machine.json"));
    TEST_ASSERT_NULL(strstr(getFile("robot.c"), "move"));
}

/**
 * The newlines of Windows are kept, and used for what is added.
 */
static void testWindowsNewlines(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "#pragma once\r\n\r\n/* STATE DEFINITION */\r\n\r\n/* TRANSITION DEFINITION */\r\nCS_EVALUATION(start);\r\nCS_EVALUATION(stop);\r\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile(
        "robot.h",
        "#pragma once\r\n\r\n#include <corstate/corstate.h>\r\n\r\n/* STATE DEFINITION */\r\nCS_ACTION(move);\r\n\r\n/* TRANSITION DEFINITION */\r\nCS_EVALUATION(start);\r\nCS_EVALUATION(stop);\r\n");
}

/**
 * A file without a final newline gets one before what is added, also after a comment.
 */
static void testNoFinalNewline(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "CS_ACTION(move);\nCS_EVALUATION(start); // the end");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h", "#include <corstate/corstate.h>\n\nCS_ACTION(move);\nCS_EVALUATION(start); // the end\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop);\n");
}

/**
 * A file that cannot be written stays as it was, and so does the other one. No temporary file is left.
 */
static void testReadOnly(void) {
    if (geteuid() == 0) {
        TEST_IGNORE_MESSAGE("root can write everything");
    }

    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, runCommand("chmod a-w robot.c"));
    TEST_ASSERT_EQUAL_INT(4, runTool("machine.json"));
    assertContains("errors", "robot.c cannot be written");
    assertFile("robot.c", "/* mine */\n");
    TEST_ASSERT_NULL(getFile("robot.h"));
    TEST_ASSERT_EQUAL_INT(0, runCommand("test \"$(ls -A | tr '\\n' ' ')\" = 'errors machine.json output robot.c '"));
}

/**
 * A file that cannot be read safely stays as it was, and so does the other one.
 */
static void testUnsafeFile(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.c", "void helper(void) {\n");
    TEST_ASSERT_EQUAL_INT(4, runTool("machine.json"));
    assertContains("errors", "robot.c:2: ");
    assertFile("robot.c", "void helper(void) {\n");
    TEST_ASSERT_NULL(getFile("robot.h"));
    TEST_ASSERT_EQUAL_INT(4, runTool("--check machine.json"));
}

/**
 * The permissions of a file stay the same, and a link stays a link.
 */
static void testPermissionsAndLink(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("real.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, runCommand("chmod 640 real.c && ln -s real.c robot.c"));
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("real.c", "/* mine */\n");
    assertContains("real.c", "CS_EVALUATION(stop)");
    TEST_ASSERT_EQUAL_INT(0, runCommand("test -L robot.c && ls -l real.c | grep '^-rw-r-----'"));
}

/**
 * The check lists the missing functions, one on each line, and writes nothing.
 */
static void testCheck(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "move\tmissing\nstart\tmissing\nstop\tmissing\n");
    TEST_ASSERT_NULL(getFile("robot.h"));
    TEST_ASSERT_NULL(getFile("robot.c"));

    putFile("robot.h", "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    putFile("robot.c", "#include \"robot.h\"\nCS_ACTION(move) {}\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "start\tmissing\n");

    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    assertFile("output", "");
}

/**
 * The file is read as the library reads it, and refused for the same reasons, with its message.
 */
static void testRefusedMachines(void) {
    TEST_ASSERT_EQUAL_INT(3, runTool("missing.json"));
    assertContains("errors", "missing.json");

    putFile("machine.json", "[]");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "SM.StateMachine");

    putFile("machine.json",
            "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\", \"parent\": 9}}, "
            "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}");
    TEST_ASSERT_EQUAL_INT(3, runTool("--check machine.json"));
    assertContains("errors", "parent 9");
    TEST_ASSERT_NULL(getFile("robot.h"));
}

/**
 * Names and paths that the library does not check, but that the tool cannot use, are refused.
 */
static void testRefusedNames(void) {
    putMachine("robot.h", "robot.c", "int", "main", "while");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "\"int\"");
    assertContains("errors", "\"main\"");
    assertContains("errors", "\"while\"");

    putMachine("robot.hpp", "robot.cpp", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    putMachine("robot.h", "robot.c", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));

    putMachine("robot.h", "robot.c", "move", "move", "stop");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "move is used both as an action and as an evaluation");
}

/**
 * Check that a machine is refused because of its paths, whatever the mode, and that nothing is written.
 * @param header The path to the header.
 * @param source The path to the source.
 * @param options The options.
 * @param mention What the message must contain.
 */
static void assertRefusedPaths(const char* header, const char* source, const char* options, const char* mention) {
    char arguments[256];

    putMachine(header, source, "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runCommand("find .. ! -name before | sort > ../before"));
    snprintf(arguments, sizeof(arguments), "%s machine.json", options);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, runTool(arguments), header);
    assertContains("errors", mention);
    snprintf(arguments, sizeof(arguments), "--check %s machine.json", options);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, runTool(arguments), header);
    TEST_ASSERT_EQUAL_INT(0, runCommand("find .. ! -name before | sort | cmp - ../before"));
}

/**
 * Only a header and a source of C or C++ are ever completed: a machine that somebody sent cannot name .bashrc.
 */
static void testRefusedExtensions(void) {
    const char* const headers[] = {"robot.hpp", "robot.hpp", "robot", "robot.txt", "robot.c", ".h/robot", "robot.hpp", "robot.hpp.sh"};
    const char* const sources[] = {".bashrc", "Makefile", "robot.cpp", "robot.cpp", "robot.c", "robot.cpp", "robot.hpp", "robot.cpp"};

    for (size_t i = 0; i < sizeof(headers) / sizeof(headers[0]); i++) {
        assertRefusedPaths(headers[i], sources[i], "", "must be a header");
        assertRefusedPaths(headers[i], sources[i], "--allow-outside", "must be a header");
    }
}

/**
 * A path that leads out of the current folder, by itself or through a link, is refused unless the user allows it.
 */
static void testOutside(void) {
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir -p work home && ln -s ../home work/linked && ln -s ../home/robot.c work/robot.c && touch home/robot.c"));

    assertRefusedPaths("../robot.h", "robot2.c", "", "../robot.h is outside of the current folder. If you trust this machine, allow it with --allow-outside");
    assertRefusedPaths("robot.h", "/tmp/corstate_robot.c", "", "/tmp/corstate_robot.c is outside");
    assertRefusedPaths("a/../../robot.h", "robot2.c", "", "outside");
    assertRefusedPaths("none/../robot.h", "robot2.c", "", "outside");

    TEST_ASSERT_EQUAL_INT(0, runCommand("cp machine.json work"));
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cp machine.json work/link.json"));
    putMachine("robot.h", "linked/other.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cp machine.json work/folder.json"));
    TEST_ASSERT_EQUAL_INT(3, runCommand("cd work && \"" CS_TOOL_PATH "\" link.json"));
    assertContains("errors", "robot.c is outside");
    TEST_ASSERT_EQUAL_INT(3, runCommand("cd work && \"" CS_TOOL_PATH "\" folder.json"));
    assertContains("errors", "linked/other.c is outside");
    assertFile("home/robot.c", "");

    TEST_ASSERT_EQUAL_INT(0, runCommand("cd work && \"" CS_TOOL_PATH "\" --allow-outside folder.json"));
    assertContains("home/other.c", "CS_ACTION(move) {}");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cd work && \"" CS_TOOL_PATH "\" --check --allow-outside folder.json"));
}

/**
 * Parts "." and "..", and links, are accepted as long as they stay in the current folder.
 */
static void testInside(void) {
    putMachine("./include/../robot.h", "source/robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir include real && ln -s real source"));
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.h", "CS_ACTION(move);");
    assertContains("real/robot.c", "CS_ACTION(move) {}");
}

/**
 * The header and the source must be two files, also through a link or a second name. A link that leads nowhere is not replaced.
 */
static void testSameFile(void) {
    putFile("robot.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, runCommand("ln -s robot.c soft.h && ln robot.c hard.h && ln -s nowhere.c lost.c"));
    assertRefusedPaths("soft.h", "robot.c", "", "two different files");
    assertRefusedPaths("hard.h", "./robot.c", "", "two different files");
    assertFile("robot.c", "/* mine */\n");

    putMachine("robot.h", "lost.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(4, runTool("machine.json"));
    assertContains("errors", "lost.c is a link to a file that does not exist");
    TEST_ASSERT_EQUAL_INT(0, runCommand("test -L lost.c && test ! -e nowhere.c && test ! -e robot.h"));
}

/**
 * A variable with the name of a function of the machine is left to the user, as both cannot exist.
 */
static void testVariableNamedAsFunction(void) {
    const char* machine =
        "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"Variable\": {\"move\": true, \"start\": false%s}, \"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, "
        "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}";
    char text[1024];

    snprintf(text, sizeof(text), machine, "");
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("errors", "the variable move is left to you: a function of the machine has this name");
    assertContains("errors", "the variable start is left to you");
    TEST_ASSERT_NULL(strstr(getFile("robot.h"), "bool"));

    snprintf(text, sizeof(text), machine, ", \"move\": false");
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "the key \"move\" twice");
}

/**
 * A function named several times is created once.
 */
static void testSharedFunction(void) {
    putMachine("robot.h", "robot.c", "move", "always", "always");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("output", "created robot.h: move, always\ncreated robot.c: move, always\n");
}

/**
 * Write a machine with variables of every type.
 * @param header The path to the header.
 * @param source The path to the source.
 */
static void putVariables(const char* header, const char* source) {
    char text[2048];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"%s\", \"%s\"], \"StateMachine\": {\"Variable\": {\"debug\": true, \"config_path\": \"a\\\\b\\\"\\n\", \"speed\": 0, \"list\": []}, "
             "\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}",
             header, source);
    putFile("machine.json", text);
}

/**
 * Only a variable whose type is certain is created: true or false, and a text in C++. The others are told to the user.
 */
static void testVariables(void) {
    putVariables("robot.hpp", "robot.cpp");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains(
        "robot.hpp",
        "#include <string>\n#include <corstate/corstate.h>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\nextern std::string config_path;\n\nextern int speed;\n\n/* STATE DEFINITION */\n");
    assertContains("robot.cpp", "/* VARIABLE DEFINITION */\nbool debug = true;\n\nstd::string config_path = \"a\\\\b\\\"\\012\";\n\nint speed = 0;\n\n/* STATE DEFINITION */\n");
    assertContains("errors", "variable list is left to you: its value does not tell its type");
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    assertFile("output", "list\tvariable\n");

    putVariables("robot.h", "robot.c");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains(
        "robot.h",
        "#include <stdbool.h>\n#include <corstate/corstate.h>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\nextern const char* config_path;\n\nextern int speed;\n\n/* STATE DEFINITION */\n");
    assertContains("robot.h", "extern const char* config_path;\n");
    assertContains("robot.c", "const char* config_path = \"a\\\\b\\\"\\012\";\n");
}

/**
 * Create a variable from a value, alone in its machine.
 * @param value The value in the file.
 * @param definition What the source must contain, or NULL when the variable is left to the user.
 * @param note What the user must be told, or NULL.
 */
static void assertVariable(const char* value, const char* definition, const char* note) {
    char text[1024];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"v.h\", \"v.c\"], \"StateMachine\": {\"Variable\": {\"value\": %s}, \"State\": {}, \"Transition\": {\"in\": {\"id\": 0, "
             "\"id_in\": \"inf\", \"id_out\": \"inf\", \"evaluation\": \"start\"}}}}}",
             value);
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, runCommand("rm -f v.h v.c"));
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "start\tmissing\nvalue\tvariable\n");
    assertFile("errors", "");

    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    TEST_ASSERT_EQUAL_INT(definition != NULL, strstr(getFile("v.h"), "value;") != NULL);
    if (definition != NULL) {
        assertContains("v.c", definition);
        assertFile("errors", "");
    } else {
        assertContains("errors", note);
    }

    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    assertFile("output", definition != NULL ? "" : "value\tvariable\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("output", "nothing to create\n");
}

/**
 * Only the value of a number gives the type of its variable, and what no type holds exactly is left to the user.
 */
static void testVariableTypes(void) {
    assertVariable("1.0", "\nint value = 1;\n", NULL);
    assertVariable("1e2", "\nint value = 100;\n", NULL);
    assertVariable("-0", "\nint value = 0;\n", NULL);
    assertVariable("2147483647", "\nint value = 2147483647;\n", NULL);
    assertVariable("-2147483648", "\nint value = -2147483648;\n", NULL);
    assertVariable("0.5", "\ndouble value = 0.5;\n", NULL);
    assertVariable("-0.1", "\ndouble value = -0.1;\n", NULL);
    assertVariable("0.30000000000000004", "\ndouble value = 0.30000000000000004;\n", NULL);
    assertVariable("2147483647.5", "\ndouble value = 2147483647.5;\n", NULL);
    assertVariable("1.25e-7", "\ndouble value = 1.25e-07;\n", NULL);
    assertVariable("true", "\nbool value = true;\n", NULL);
    assertVariable("\"\"", "\nconst char* value = \"\";\n", NULL);

    assertVariable("2147483648", NULL, "note: the variable value is left to you: its value is a whole number too large for an int\n");
    assertVariable("-2147483649", NULL, "too large for an int");
    assertVariable("3000000000", NULL, "too large for an int");
    assertVariable("1e30", NULL, "too large for an int");
    assertVariable("1e400", NULL, "too large for a double");
    assertVariable("-1e400", NULL, "too large for a double");
    assertVariable("null", NULL, "does not tell its type");
    assertVariable("[]", NULL, "does not tell its type");
    assertVariable("{}", NULL, "does not tell its type");
}

/**
 * A name that no variable can have is told, and never listed: the code cannot answer it.
 */
static void testVariableNames(void) {
    putFile("machine.json",
            "{\"SM\": {\"path\": [\"v.h\", \"v.c\"], \"StateMachine\": {\"Variable\": {\"my var\": 1, \"int\": 1, \"start\": 1, \"SPEED\": 1}, \"State\": {}, "
            "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": \"inf\", \"evaluation\": \"start\"}}}}}");
    putFile("v.h", "#define SPEED 3\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "start\tmissing\n");
    assertContains("errors", "the variable \"my var\" is left to you: this is not a name for a variable");
    assertContains("errors", "the variable \"int\" is left to you");
    assertContains("errors", "the variable start is left to you: a function of the machine has this name");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    TEST_ASSERT_NULL(strstr(getFile("v.c"), " = "));
}

/**
 * A variable that one of the files already has is never created, whatever its type.
 */
static void testExistingVariables(void) {
    putVariables("robot.hpp", "robot.cpp");
    putFile("robot.hpp", "#ifndef R\n#define R\n#include <string>\nextern const std::string config_path;\n#endif\n");
    putFile("robot.cpp", "#include \"robot.hpp\"\nstatic int debug = 3;\nfloat speed;\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    TEST_ASSERT_NULL(strstr(getFile("robot.hpp"), "debug"));
    TEST_ASSERT_NULL(strstr(getFile("robot.cpp"), "config_path"));
    TEST_ASSERT_NULL(strstr(getFile("errors"), "speed"));
}

/**
 * The command line: help and version, and a message for anything wrong.
 */
static void testCommandLine(void) {
    TEST_ASSERT_EQUAL_INT(0, runTool("--help"));
    assertContains("output", "Exit codes:");
    assertContains("output", "--check");
    assertContains("output", "--convert");
    assertContains("output", "\"sources\"");
    assertContains("output", "the word variable");
    assertContains("output", "  old form ");
    assertContains("output", "--system linux or --system macos");
    assertContains("output", "  label of another system ");
    assertContains("output", "  wrong macro ");
    assertContains("output", "  needs extern \"C\" or an asm label ");
    TEST_ASSERT_EQUAL_INT(0, runTool("--version"));

    const char* const wrong[] = {"",
                                 "--check",
                                 "--other",
                                 "-f",
                                 "a.json b.json",
                                 "--other a.json",
                                 "--check a.json b.json",
                                 "a.json --check",
                                 "--check --allow-outside",
                                 "--check ''",
                                 "--dry-run a.json",
                                 "--check --convert a.json",
                                 "--convert"};
    for (size_t i = 0; i < sizeof(wrong) / sizeof(wrong[0]); i++) {
        TEST_ASSERT_EQUAL_INT(2, runTool(wrong[i]));
        assertContains("errors", "Usage:");
        assertFile("output", "");
    }
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testPathWithoutFolder);
    RUN_TEST(testLooseNames);
    RUN_TEST(testLongLine);
    RUN_TEST(testFinalTransitions);
    RUN_TEST(testNewC);
    RUN_TEST(testNewCpp);
    RUN_TEST(testOwnerHeader);
    RUN_TEST(testIdempotence);
    RUN_TEST(testNoSections);
    RUN_TEST(testMissingInclude);
    RUN_TEST(testFolders);
    RUN_TEST(testCurrentFolder);
    RUN_TEST(testDefinedInSource);
    RUN_TEST(testLibraryInclude);
    RUN_TEST(testReasonsCpp);
    RUN_TEST(testReasonsC);
    RUN_TEST(testOldForms);
    RUN_TEST(testNoFalseAlarm);
    RUN_TEST(testHeaderNotIncluded);
    RUN_TEST(testRemaining);
    RUN_TEST(testDefinedInHeader);
    RUN_TEST(testWindowsNewlines);
    RUN_TEST(testNoFinalNewline);
    RUN_TEST(testReadOnly);
    RUN_TEST(testUnsafeFile);
    RUN_TEST(testPermissionsAndLink);
    RUN_TEST(testCheck);
    RUN_TEST(testRefusedMachines);
    RUN_TEST(testRefusedNames);
    RUN_TEST(testRefusedExtensions);
    RUN_TEST(testOutside);
    RUN_TEST(testInside);
    RUN_TEST(testSameFile);
    RUN_TEST(testVariableNamedAsFunction);
    RUN_TEST(testSharedFunction);
    RUN_TEST(testVariables);
    RUN_TEST(testVariableTypes);
    RUN_TEST(testVariableNames);
    RUN_TEST(testExistingVariables);
    RUN_TEST(testCommandLine);

    return UNITY_END();
}
