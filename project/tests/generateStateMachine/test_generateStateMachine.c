/*
 * File: test_generateStateMachine.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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
    "#include <iostream>\n"                \
    "\n"                                   \
    "class Camera;   // kept   as it is\n" \
    "\n"                                   \
    "/* VARIABLE DEFINITION */\n"          \
    "extern std::string config_path;\n"    \
    "\n"                                   \
    "/* STATE DEFINITION */\n"             \
    "void readConfig() asm(\"readConfig\");\n"
#define OWNER_MIDDLE                \
    "\n"                            \
    "/* TRANSITION DEFINITION */\n" \
    "int in() asm(\"in\");\n"       \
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
    putFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\n/* TRANSITION DEFINITION */\nint start(void);\n\n#endif\n");
    putFile("robot.c", "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\n/* TRANSITION DEFINITION */\nint start(void) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertFile("robot.h",
               "#ifndef ROBOT_H\n#define ROBOT_H\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\nvoid move(void);\n\n"
               "/* TRANSITION DEFINITION */\nint start(void);\n\nint stop(void);\n\n#endif\n");
    assertFile("robot.c",
               "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\nvoid move(void) {}\n\n"
               "/* TRANSITION DEFINITION */\nint start(void) { return 1; }\n\nint stop(void) { return 0; }\n");
}

/**
 * Bug of version 1: lines were cut at 255 characters, so a name after the cut or across it was lost.
 */
static void testLongLine(void) {
    char header[4096];

    putMachine("robot.h", "robot.c", "move", "start", "stop");
    snprintf(header, sizeof(header), "#ifndef ROBOT_H\n#define ROBOT_H\nint a%0241d; void move(void); int start(void); /* %0600d */ int stop(void);\n#endif\n", 1, 2);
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
    assertContains("robot.c", "int start(void)");

    snprintf(text, sizeof(text), "%s%s}, \"Variable\": {}}}}", start, finals);
    putFile("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, runTool("-f machine.json"));
    assertContains("robot.c", "int stop(void) { return 0; }\n");
}

/**
 * The C form of new files.
 */
static void testNewC(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n\n/* STATE DEFINITION */\nvoid move(void);\n\n/* TRANSITION DEFINITION */\nint start(void);\n\nint stop(void);\n\n#endif\n");
    assertFile("robot.c", "#include \"robot.h\"\n\n/* STATE DEFINITION */\nvoid move(void) {}\n\n/* TRANSITION DEFINITION */\nint start(void) { return 0; }\n\nint stop(void) { return 0; }\n");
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
        assertContains(headers[i], "\n\n/* STATE DEFINITION */\nvoid move() asm(\"move\");\n\n/* TRANSITION DEFINITION */\nint start() asm(\"start\");\n\nint stop() asm(\"stop\");\n\n#endif\n");
        assertContains(sources[i], "\n\n/* STATE DEFINITION */\nvoid move() {}\n\n/* TRANSITION DEFINITION */\nint start() { return 0; }\n\nint stop() { return 0; }\n");
    }
}

/**
 * The header of the owner is completed in each section, and every line it had stays the same, in the same order.
 */
static void testOwnerHeader(void) {
    putMachine("StateMachine.hpp", "StateMachine.cpp", "initCamera", "in", "validConfig");
    putFile("StateMachine.hpp", OWNER_START OWNER_MIDDLE OWNER_END);
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("StateMachine.hpp", OWNER_START "\nvoid initCamera() asm(\"initCamera\");\n" OWNER_MIDDLE "\nint validConfig() asm(\"validConfig\");\n" OWNER_END);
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
    putFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nint start(void);\n#ifdef __cplusplus\n}\n#endif\n#endif // ROBOT_H\n");
    putFile("robot.c", "#include <stdio.h>\n#include \"robot.h\"\nint start(void)\n{\n    return 1;\n}");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h",
               "#ifndef ROBOT_H\n#define ROBOT_H\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nint start(void);\n#ifdef __cplusplus\n}\n#endif\n\n"
               "/* STATE DEFINITION */\nvoid move(void);\n\n/* TRANSITION DEFINITION */\nint stop(void);\n\n#endif // ROBOT_H\n");
    assertFile("robot.c",
               "#include <stdio.h>\n#include \"robot.h\"\nint start(void)\n{\n    return 1;\n}\n\n"
               "/* STATE DEFINITION */\nvoid move(void) {}\n\n/* TRANSITION DEFINITION */\nint stop(void) { return 0; }\n");
}

/**
 * An existing source gets the #include of the header when it lacks it, before its functions.
 */
static void testMissingInclude(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\nint start() { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\n#include \"robot.hpp\"\n\nint start() { return 1; }\n");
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
 * A function that the source defines as extern "C" is declared in the same way, or the compiler would refuse it.
 */
static void testExternC(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.cpp", "#include \"robot.hpp\"\n\nextern \"C\" void move() {}\n\nextern \"C\" {\nint start() { return 1; }\n}\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.hpp", "\nextern \"C\" void move();\n");
    assertContains("robot.hpp", "\nextern \"C\" int start();\n");
    assertContains("robot.hpp", "\nint stop() asm(\"stop\");\n");
    assertContains("output", "completed robot.cpp: stop\n");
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
    assertFile("output", "nothing to create\n");
    assertFile(headerName, header);
    assertFile(sourceName, source);
    TEST_ASSERT_EQUAL_INT(code, strstr(getFile("errors"), "will not load") != NULL);
}

/**
 * Each reason in C++, on functions that the tool leaves to the user.
 */
static void testReasonsCpp(void) {
    assertCheck(true, "void move();\nint start() asm(\"start\");\nint stop() asm(\"stop\");\n", "#include \"robot.hpp\"\nvoid move() {}\nstatic int start() { return 1; }\nint stop();\n",
                "move\tneeds extern \"C\" or an asm label\nstart\tstatic\nstop\tdeclared but not defined\n");
    assertCheck(true, "inline void move() {}\nconstexpr int start() { return 1; }\nstatic inline int stop() { return 1; }\n", "#include \"robot.hpp\"\n",
                "move\tinline\nstart\tinline\nstop\tstatic\n");
}

/**
 * Each reason in C, where a name is always plain, and where a declaration without inline makes the function exist.
 */
static void testReasonsC(void) {
    assertCheck(false, "void move(void);\nint stop(void);\n", "#include \"robot.h\"\nvoid move(void);\nstatic int start(void) { return 1; }\ninline int stop(void) { return 1; }\n",
                "move\tdeclared but not defined\nstart\tstatic\n");
    assertCheck(false, "inline void move(void) {}\nint start(void);\nint stop(void);\n", "#include \"robot.h\"\nint start(void) { return 1; }\nint stop(void) { return 1; }\n", "move\tinline\n");
}

/**
 * The style of the owner, labels in the header and plain definitions in the source, and the other right ones are accepted.
 */
static void testNoFalseAlarm(void) {
    const char* source = "#include \"robot.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n";

    assertCheck(true, "void move() asm(\"move\");\nint start() asm(\"start\");\nint stop() asm(\"stop\");\n", source, "");
    assertCheck(true, "extern \"C\" void move();\nextern \"C\" {\nint start();\nint stop();\n}\n", source, "");
    assertCheck(true, "#include \"names.h\"\nEXPORT void move();\nBEGIN_C\nint start();\nint stop();\nEND_C\n", source, "");
    assertCheck(true, "#ifdef ROBOT\nvoid move();\nint start();\nint stop();\n#endif\n", source, "");
    assertCheck(true, "void moveRobot() asm(\"move\");\nint start() asm(\"start\");\nint stop() asm(\"stop\");\n",
                "#include \"robot.hpp\"\nvoid moveRobot() {}\nint start() { return 1; }\nint stop() { return 1; }\n", "");
    assertCheck(true, "namespace robot {\nvoid move() asm(\"move\");\n}\nint start() asm(\"start\");\nint stop() asm(\"stop\");\n",
                "#include \"robot.hpp\"\nnamespace robot {\nvoid move() {}\n}\nint start() { return 1; }\nint stop() { return 1; }\n", "");
    assertCheck(false, "void move(void);\nint start(void);\nint stop(void);\n", "#include \"robot.h\"\nvoid move(void) {}\nint start(void) { return 1; }\nint stop(void) { return 1; }\n", "");
}

/**
 * A C++ source without any #include cannot have the labels of the header. With another one, it may, so only a warning is given.
 */
static void testHeaderNotIncluded(void) {
    const char* header = "void move() asm(\"move\");\nint start() asm(\"start\");\nint stop() asm(\"stop\");\n";

    assertCheck(true, header, "extern \"C\" void move() {}\nint start() { return 1; }\nextern \"C\" int stop() { return 1; }\n", "start\tneeds extern \"C\" or an asm label\n");
    assertCheck(true, header, "#include \"all.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n", "");
    assertContains("errors", "warning: robot.cpp does not include robot.hpp");
}

/**
 * The missing functions are created even when others are left to the user, who is told in both modes.
 */
static void testRemaining(void) {
    putMachine("robot.hpp", "robot.cpp", "move", "start", "stop");
    putFile("robot.hpp", "void move();\nint start();\n");
    putFile("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "move\tneeds extern \"C\" or an asm label\nstart\tmissing\nstop\tmissing\n");

    TEST_ASSERT_EQUAL_INT(1, runTool("machine.json"));
    assertContains("robot.cpp", "int stop() { return 0; }\n");
    assertContains("errors", "move is left to you, and the machine will not load: needs extern \"C\" or an asm label\n");
    assertContains("errors", "start is left to you");
    TEST_ASSERT_NULL(strstr(getFile("errors"), "stop"));
}

/**
 * A function that the header defines is not defined again in the source.
 */
static void testDefinedInHeader(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\nstatic inline void move(void) {}\n#endif\n");
    TEST_ASSERT_EQUAL_INT(1, runTool("machine.json"));
    TEST_ASSERT_NULL(strstr(getFile("robot.c"), "move"));
}

/**
 * The newlines of Windows are kept, and used for what is added.
 */
static void testWindowsNewlines(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "#pragma once\r\n\r\n/* STATE DEFINITION */\r\n\r\n/* TRANSITION DEFINITION */\r\nint start(void);\r\nint stop(void);\r\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h", "#pragma once\r\n\r\n/* STATE DEFINITION */\r\nvoid move(void);\r\n\r\n/* TRANSITION DEFINITION */\r\nint start(void);\r\nint stop(void);\r\n");
}

/**
 * A file without a final newline gets one before what is added, also after a comment.
 */
static void testNoFinalNewline(void) {
    putMachine("robot.h", "robot.c", "move", "start", "stop");
    putFile("robot.h", "void move(void);\nint start(void); // the end");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("robot.h", "void move(void);\nint start(void); // the end\n\n/* TRANSITION DEFINITION */\nint stop(void);\n");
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
    assertContains("real.c", "int stop(void)");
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

    putFile("robot.h", "void move(void);\nint start(void);\nint stop(void);\n");
    putFile("robot.c", "#include \"robot.h\"\nvoid move(void) {}\nint stop(void) { return 1; }\n");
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
    putMachine("robot.h", "robot.c", "move", "move", "stop");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "move is used both as an action and as an evaluation");

    putMachine("robot.h", "robot.c", "2move", "go on", "while");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    assertContains("errors", "\"2move\"");
    assertContains("errors", "\"go on\"");
    assertContains("errors", "\"while\"");

    putMachine("robot.hpp", "robot.cpp", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
    putMachine("robot.h", "robot.c", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));

    putMachine("robot.c", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, runTool("machine.json"));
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
    assertContains("robot.hpp", "#include <string>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\nextern std::string config_path;\n\n/* STATE DEFINITION */\n");
    assertContains("robot.cpp", "/* VARIABLE DEFINITION */\nbool debug = true;\n\nstd::string config_path = \"a\\\\b\\\"\\012\";\n\n/* STATE DEFINITION */\n");
    assertContains("errors", "variable speed is left to you");
    assertContains("errors", "variable list is left to you");

    putVariables("robot.h", "robot.c");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.h", "#include <stdbool.h>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\n/* STATE DEFINITION */\n");
    TEST_ASSERT_NULL(strstr(getFile("robot.h"), "config_path"));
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
    assertContains("output", "  needs extern \"C\" or an asm label ");
    TEST_ASSERT_EQUAL_INT(0, runTool("--version"));

    const char* const wrong[] = {"", "--check", "--other", "-f", "a.json b.json", "--other a.json", "--check a.json b.json"};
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
    RUN_TEST(testExternC);
    RUN_TEST(testReasonsCpp);
    RUN_TEST(testReasonsC);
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
    RUN_TEST(testSharedFunction);
    RUN_TEST(testVariables);
    RUN_TEST(testExistingVariables);
    RUN_TEST(testCommandLine);

    return UNITY_END();
}
