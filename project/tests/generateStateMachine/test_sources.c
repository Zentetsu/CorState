/*
 * File: test_sources.c
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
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

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "generateStateMachine/toolRunner.h"
#include "unity.h"

/* A complete header and a complete source, for tests about the other files. */
#define HEADER_TEXT "#include <corstate/corstate.h>\nCS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n"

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
 * Write a machine that names the action move, the evaluations start and stop, and the variables speed and text.
 * @param isCpp Whether its header and its source, robot, are in C++.
 * @param sources The value of the key sources, as written in the file.
 */
static void putListing(bool isCpp, const char* sources) {
    char text[2048];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"robot.%s\", \"robot.%s\"], \"sources\": %s, \"StateMachine\": {\"Variable\": {\"speed\": 0.5, \"text\": \"a\"}, \"State\": {\"s\": {\"id\": 1, \"action\": "
             "\"move\"}}, \"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", "
             "\"evaluation\": \"stop\"}}}}}",
             isCpp ? "hpp" : "h", isCpp ? "cpp" : "c", sources);
    putFile("machine.json", text);
}

/**
 * Functions and variables of the listed files are there: they are not created again, and these files do not change. The others
 * go into the files of path.
 */
static void testCreation(void) {
    const char* camera = "#include \"camera.hpp\"\nCS_ACTION(move) {}\n";
    const char* cameraHeader = "#include <corstate/corstate.h>\nCS_ACTION(move);\nextern double speed;\n";

    putListing(true, "[\"camera.hpp\", \"src/camera.cpp\"]");
    putFile("camera.hpp", cameraHeader);
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir src"));
    putFile("src/camera.cpp", camera);
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "start\tmissing\nstop\tmissing\ntext\tvariable\n");

    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("output", "created robot.hpp: start, stop, text\ncreated robot.cpp: start, stop, text\n");
    assertFile("camera.hpp", cameraHeader);
    assertFile("src/camera.cpp", camera);
    TEST_ASSERT_NULL(strstr(getFile("robot.hpp"), "move"));
    TEST_ASSERT_NULL(strstr(getFile("robot.cpp"), "speed"));

    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertFile("output", "nothing to create\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    assertFile("output", "");
}

/**
 * A function that only a listed header declares is defined in the source, and not declared twice.
 */
static void testDeclaredOnly(void) {
    putListing(false, "[\"all.h\"]");
    putFile("all.h", HEADER_TEXT);
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertContains("output", "move\tmissing\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("robot.c", "CS_ACTION(move) {}\n");
    TEST_ASSERT_NULL(strstr(getFile("robot.h"), "move"));
}

/**
 * Without the key, or with an empty list, nothing changes.
 */
static void testEmptyList(void) {
    putListing(false, "[]");
    TEST_ASSERT_EQUAL_INT(0, runTool("machine.json"));
    assertContains("output", "created robot.c: move, start, stop, speed, text\n");
}

/**
 * Check what --check says when one listed file has everything, and that the messages name this file.
 * @param isCpp Whether the machine is in C++.
 * @param name The name of the listed file.
 * @param text Its content.
 * @param output The answer.
 * @param message What the messages of the creation must contain, or NULL when there is none.
 */
static void assertCheck(bool isCpp, const char* name, const char* text, const char* output, const char* message) {
    char list[64];

    snprintf(list, sizeof(list), "[\"%s\"]", name);
    putListing(isCpp, list);
    putFile(name, text);
    putFile(isCpp ? "robot.hpp" : "robot.h", "extern int speed, text;\n");
    putFile(isCpp ? "robot.cpp" : "robot.c", "");
    TEST_ASSERT_EQUAL_INT_MESSAGE(*output != '\0', runTool("--check machine.json"), text);
    assertFile("output", output);

    if (message != NULL) {
        assertContains("errors", name);
        runTool("machine.json");
        assertContains("errors", message);
    }
}

/**
 * The reasons are the same as for the source of path, in the language of each listed file.
 */
static void testReasons(void) {
    const char* others = "CS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n";
    char text[512];

    snprintf(text, sizeof(text), "CS_ACTION(move) {}\n%s", others);
    assertCheck(false, "camera.c", text, "", NULL);
    snprintf(text, sizeof(text), "void move(void) {}\n%s", others);
    assertCheck(false, "camera.c", text, "move\told form\n", "move is left to you, and the machine will not load: old form in camera.c, see --convert\n");
    snprintf(text, sizeof(text), "CS_EVALUATION(move) { return 1; }\n%s", others);
    assertCheck(false, "camera.c", text, "move\twrong macro\n", "wrong macro in camera.c\n");
    snprintf(text, sizeof(text), "static CS_ACTION(move) {}\n%s", others);
    assertCheck(true, "camera.cpp", text, "move\tstatic\n", "static in camera.cpp\n");
    snprintf(text, sizeof(text), "CS_ACTION(move);\n%s", others);
    assertCheck(true, "camera.cpp", text, "move\tdeclared but not defined\n", "declared but not defined in camera.cpp\n");
    snprintf(text, sizeof(text), "inline CS_ACTION(move) {}\n%s", others);
    assertCheck(true, "camera.cpp", text, "move\tinline\n", "inline in camera.cpp\n");

    snprintf(text, sizeof(text), "void csAction_move(void) {}\n%s", others);
    assertCheck(true, "camera.cpp", text, "move\tneeds extern \"C\" or an asm label\n", "in camera.cpp\n");
    assertCheck(true, "camera.c", text, "", NULL);
    assertCheck(false, "camera.cpp", text, "move\tneeds extern \"C\" or an asm label\n", "in camera.cpp\n");
}

/**
 * Of two files with the same name, the one where the library finds the function counts, whatever the order.
 */
static void testBestFile(void) {
    putListing(false, "[\"first.c\", \"second.c\"]");
    putFile("robot.h", HEADER_TEXT "extern int speed, text;\n");
    putFile("robot.c", "static void move(int speed) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    putFile("first.c", "#include \"robot.h\"\nCS_ACTION(move);\n");
    putFile("second.c", "CS_ACTION(move) {}\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runTool("--convert machine.json"));
    assertFile("output", "nothing to convert\n");
}

/**
 * Check that a value of the key is refused in every mode, and that nothing is written.
 * @param sources The value.
 * @param code The exit code expected.
 * @param mention What the message must contain.
 */
static void assertRefused(const char* sources, int code, const char* mention) {
    const char* const modes[] = {"machine.json", "--check machine.json", "--convert machine.json"};

    putListing(false, sources);
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(code, runTool(modes[i]), sources);
        assertContains("errors", mention);
        TEST_ASSERT_NULL(getFile("robot.h"));
        TEST_ASSERT_NULL(getFile("robot.c"));
    }
}

/**
 * The key is a list of paths to code, inside of the folder, each once. The files must exist and be readable.
 */
static void testRefused(void) {
    putFile("camera.c", "");
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir folder.c && ln -s camera.c link.c && ln camera.c hard.c && ln -s /etc outside && ln -s lost.h dangling.h"));

    assertRefused("\"camera.c\"", 3, "SM.sources must be a list of paths");
    assertRefused("null", 3, "SM.sources must be a list of paths");
    assertRefused("{\"a\": \"camera.c\"}", 3, "SM.sources must be a list of paths");
    assertRefused("[\"camera.c\", 1]", 3, "SM.sources must be a list of paths");
    assertRefused("[\"\"]", 3, "SM.sources can only list headers");
    assertRefused("[\".bashrc\"]", 3, "not \".bashrc\"");
    assertRefused("[\"camera.py\"]", 3, "not \"camera.py\"");
    assertRefused("[\"/tmp/camera.c\"]", 3, "/tmp/camera.c is outside of the current folder");
    assertRefused("[\"../camera.c\"]", 3, "../camera.c is outside");
    assertRefused("[\"outside/camera.c\"]", 3, "outside/camera.c is outside");
    assertRefused("[\"./robot.c\"]", 3, "lists ./robot.c, which is already in SM.path");
    assertRefused("[\"robot.h\"]", 3, "lists robot.h, which is already in SM.path");
    assertRefused("[\"camera.c\", \"folder.c/../camera.c\"]", 3, "the same file twice: camera.c and folder.c/../camera.c");
    assertRefused("[\"camera.c\", \"link.c\"]", 3, "the same file twice");
    assertRefused("[\"camera.c\", \"hard.c\"]", 3, "the same file twice");
    assertRefused("[\"lost.c\"]", 4, "lost.c does not exist, and SM.sources lists it");
    assertRefused("[\"dangling.h\"]", 4, "dangling.h is a link to a file that does not exist");
    assertRefused("[\"folder.c\"]", 4, "folder.c cannot be read");

    putFile("broken.c", "void f(void) {\n");
    assertRefused("[\"broken.c\"]", 4, "broken.c:2: a brace, a parenthesis or a bracket is not closed");
}

/**
 * A file out of the folder is read with the option.
 */
static void testAllowedOutside(void) {
    putListing(false, "[\"../camera.c\"]");
    TEST_ASSERT_EQUAL_INT(0, runCommand("mkdir work && mv machine.json work && echo 'CS_ACTION(move) {}' > camera.c"));
    TEST_ASSERT_EQUAL_INT(3, runCommand("cd work && \"" CS_TOOL_PATH "\" machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runCommand("cd work && \"" CS_TOOL_PATH "\" --allow-outside machine.json"));
    TEST_ASSERT_NULL(strstr(getFile("work/robot.c"), "move"));
}

/**
 * Write a program in the old form: the header, the source and two listed files.
 */
static void putOldProgram(void) {
    putListing(true, "[\"camera.hpp\", \"camera.cpp\", \"wheels.cpp\"]");
    putFile("robot.hpp", "#pragma once\n#include <string>\nvoid move() asm(\"move\");\nextern double speed;\nextern std::string text;\n");
    putFile("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\n");
    putFile("camera.hpp", "#pragma once\nint start() asm(\"start\"); // ready\n");
    putFile("camera.cpp", "#include \"camera.hpp\"\n\nint start()\n{\n    return 1;\n}\n");
    putFile("wheels.cpp", "#include <cmath>\n\nextern \"C\" int stop() { return 1; }\n");
}

/**
 * The conversion rewrites the listed files too, and gives each the #include that it lacks.
 */
static void testConversion(void) {
    putOldProgram();
    TEST_ASSERT_EQUAL_INT(1, runTool("--check machine.json"));
    assertFile("output", "move\told form\nstart\told form\nstop\told form\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("--convert --dry-run machine.json"));
    assertContains("output", "+++ camera.cpp\n@@ -1,6 +1,6 @@\n #include \"camera.hpp\"\n \n-int start()\n+CS_EVALUATION(start)\n {\n");
    assertContains("camera.cpp", "int start()\n");

    TEST_ASSERT_EQUAL_INT(0, runTool("--convert machine.json"));
    assertFile("output", "converted robot.hpp: move\nconverted robot.cpp: move\nconverted camera.hpp: start\nconverted camera.cpp: start\nconverted wheels.cpp: stop\n");
    assertFile("robot.cpp", "#include \"robot.hpp\"\nCS_ACTION(move) {}\n");
    assertFile("camera.hpp", "#pragma once\n\n#include <corstate/corstate.h>\n\nCS_EVALUATION(start); // ready\n");
    assertFile("camera.cpp", "#include \"camera.hpp\"\n\nCS_EVALUATION(start)\n{\n    return 1;\n}\n");
    assertFile("wheels.cpp", "#include <cmath>\n#include <corstate/corstate.h>\n\nextern \"C\" CS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, runTool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, runTool("--convert machine.json"));
    assertFile("output", "nothing to convert\n");
}

/**
 * One function that cannot be converted, or one file that cannot be written, leaves all of them as they were.
 */
static void testConversionRefused(void) {
    putOldProgram();
    putFile("wheels.cpp", "extern \"C\" bool stop() { return true; }\n");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cat *.hpp *.cpp > before"));
    TEST_ASSERT_EQUAL_INT(4, runTool("--convert machine.json"));
    assertContains("errors", "wheels.cpp:1: stop cannot be converted, because of \"bool\"");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cat *.hpp *.cpp | cmp - before"));

    if (geteuid() == 0) {
        TEST_IGNORE_MESSAGE("root can write everything");
    }

    putOldProgram();
    TEST_ASSERT_EQUAL_INT(0, runCommand("cat *.hpp *.cpp > before && chmod a-w wheels.cpp"));
    TEST_ASSERT_EQUAL_INT(4, runTool("--convert machine.json"));
    assertContains("errors", "wheels.cpp cannot be written");
    TEST_ASSERT_EQUAL_INT(0, runCommand("cat *.hpp *.cpp | cmp - before && test -z \"$(ls -A | grep '^\\.')\""));
}

/**
 * Run the tests of the key sources.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreation);
    RUN_TEST(testDeclaredOnly);
    RUN_TEST(testEmptyList);
    RUN_TEST(testReasons);
    RUN_TEST(testBestFile);
    RUN_TEST(testRefused);
    RUN_TEST(testAllowedOutside);
    RUN_TEST(testConversion);
    RUN_TEST(testConversionRefused);

    return UNITY_END();
}
