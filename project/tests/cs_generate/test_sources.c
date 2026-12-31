/*
 * File: test_sources.c
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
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

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "cs_generate/tool_runner.h"
#include "unity.h"

/* A complete header and a complete source, for tests about the other files. */
#define HEADER_TEXT "#include <corstate/corstate.h>\nCS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n"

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
 * Write a machine that names the action move, the evaluations start and stop, and the variables speed and text.
 * @param is_cpp Whether its header and its source, robot, are in C++.
 * @param sources The value of the key sources, as written in the file.
 */
static void put_listing(bool is_cpp, const char* sources) {
    char text[2048];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"robot.%s\", \"robot.%s\"], \"sources\": %s, \"StateMachine\": {\"Variable\": {\"speed\": 0.5, \"text\": \"a\"}, \"State\": {\"s\": {\"id\": 1, \"action\": "
             "\"move\"}}, \"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}, \"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", "
             "\"evaluation\": \"stop\"}}}}}",
             is_cpp ? "hpp" : "h", is_cpp ? "cpp" : "c", sources);
    cs_tool_runner_put_file("machine.json", text);
}

/**
 * Functions and variables of the listed files are there: they are not created again, and these files do not change. The others
 * go into the files of path.
 */
static void test_creation(void) {
    const char* camera = "#include \"camera.hpp\"\nCS_ACTION(move) {}\n";
    const char* camera_header = "#include <corstate/corstate.h>\nCS_ACTION(move);\nextern double speed;\n";

    put_listing(true, "[\"camera.hpp\", \"src/camera.cpp\"]");
    cs_tool_runner_put_file("camera.hpp", camera_header);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir src"));
    cs_tool_runner_put_file("src/camera.cpp", camera);
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "start\tmissing\nstop\tmissing\ntext\tvariable\n");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("output", "created robot.hpp: start, stop, text\ncreated robot.cpp: start, stop, text\n");
    assert_file("camera.hpp", camera_header);
    assert_file("src/camera.cpp", camera);
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.hpp"), "move"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.cpp"), "speed"));

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("output", "nothing to create\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "");
}

/**
 * A function that only a listed header declares is defined in the source, and not declared twice.
 */
static void test_declared_only(void) {
    put_listing(false, "[\"all.h\"]");
    cs_tool_runner_put_file("all.h", HEADER_TEXT);
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_contains("output", "move\tmissing\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.c", "CS_ACTION(move) {}\n");
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.h"), "move"));
}

/**
 * Without the key, or with an empty list, nothing changes.
 */
static void test_empty_list(void) {
    put_listing(false, "[]");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("output", "created robot.c: move, start, stop, speed, text\n");
}

/**
 * Check what --check says when one listed file has everything, and that the messages name this file.
 * @param is_cpp Whether the machine is in C++.
 * @param name The name of the listed file.
 * @param text Its content.
 * @param output The answer.
 * @param message What the messages of the creation must contain, or NULL when there is none.
 */
static void assert_check(bool is_cpp, const char* name, const char* text, const char* output, const char* message) {
    char list[64];

    snprintf(list, sizeof(list), "[\"%s\"]", name);
    put_listing(is_cpp, list);
    cs_tool_runner_put_file(name, text);
    cs_tool_runner_put_file(is_cpp ? "robot.hpp" : "robot.h", "extern int speed, text;\n");
    cs_tool_runner_put_file(is_cpp ? "robot.cpp" : "robot.c", "");
    TEST_ASSERT_EQUAL_INT_MESSAGE(*output != '\0', cs_tool_runner_run_tool("--check machine.json"), text);
    assert_file("output", output);

    if (message != NULL) {
        assert_contains("errors", name);
        cs_tool_runner_run_tool("machine.json");
        assert_contains("errors", message);
    }
}

/**
 * The reasons are the same as for the source of path, in the language of each listed file.
 */
static void test_reasons(void) {
    const char* others = "CS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n";
    char text[512];

    snprintf(text, sizeof(text), "CS_ACTION(move) {}\n%s", others);
    assert_check(false, "camera.c", text, "", NULL);
    snprintf(text, sizeof(text), "void move(void) {}\n%s", others);
    assert_check(false, "camera.c", text, "move\told form\n", "move is left to you, and the machine will not load: old form in camera.c, see --convert\n");
    snprintf(text, sizeof(text), "CS_EVALUATION(move) { return 1; }\n%s", others);
    assert_check(false, "camera.c", text, "move\twrong macro\n", "wrong macro in camera.c\n");
    snprintf(text, sizeof(text), "static CS_ACTION(move) {}\n%s", others);
    assert_check(true, "camera.cpp", text, "move\tstatic\n", "static in camera.cpp\n");
    snprintf(text, sizeof(text), "CS_ACTION(move);\n%s", others);
    assert_check(true, "camera.cpp", text, "move\tdeclared but not defined\n", "declared but not defined in camera.cpp\n");
    snprintf(text, sizeof(text), "inline CS_ACTION(move) {}\n%s", others);
    assert_check(true, "camera.cpp", text, "move\tinline\n", "inline in camera.cpp\n");

    snprintf(text, sizeof(text), "void cs_action_move(void) {}\n%s", others);
    assert_check(true, "camera.cpp", text, "move\tneeds extern \"C\" or an asm label\n", "in camera.cpp\n");
    assert_check(true, "camera.c", text, "", NULL);
    assert_check(false, "camera.cpp", text, "move\tneeds extern \"C\" or an asm label\n", "in camera.cpp\n");
}

/**
 * Of two files with the same name, the one where the library finds the function counts, whatever the order.
 */
static void test_best_file(void) {
    put_listing(false, "[\"first.c\", \"second.c\"]");
    cs_tool_runner_put_file("robot.h", HEADER_TEXT "extern int speed, text;\n");
    cs_tool_runner_put_file("robot.c", "static void move(int speed) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
    cs_tool_runner_put_file("first.c", "#include \"robot.h\"\nCS_ACTION(move);\n");
    cs_tool_runner_put_file("second.c", "CS_ACTION(move) {}\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "nothing to convert\n");
}

/**
 * Check that a value of the key is refused in every mode, and that nothing is written.
 * @param sources The value.
 * @param code The exit code expected.
 * @param mention What the message must contain.
 */
static void assert_refused(const char* sources, int code, const char* mention) {
    const char* const modes[] = {"machine.json", "--check machine.json", "--convert machine.json"};

    put_listing(false, sources);
    for (size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(code, cs_tool_runner_run_tool(modes[i]), sources);
        assert_contains("errors", mention);
        TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
        TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.c"));
    }
}

/**
 * The key is a list of paths to code, inside of the folder, each once. The files must exist and be readable.
 */
static void test_refused(void) {
    cs_tool_runner_put_file("camera.c", "");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir folder.c && ln -s camera.c link.c && ln camera.c hard.c && ln -s /etc outside && ln -s lost.h dangling.h"));

    assert_refused("\"camera.c\"", 3, "SM.sources must be a list of paths");
    assert_refused("null", 3, "SM.sources must be a list of paths");
    assert_refused("{\"a\": \"camera.c\"}", 3, "SM.sources must be a list of paths");
    assert_refused("[\"camera.c\", 1]", 3, "SM.sources must be a list of paths");
    assert_refused("[\"\"]", 3, "SM.sources can only list headers");
    assert_refused("[\".bashrc\"]", 3, "not \".bashrc\"");
    assert_refused("[\"camera.py\"]", 3, "not \"camera.py\"");
    assert_refused("[\"/tmp/camera.c\"]", 3, "/tmp/camera.c is outside of the current folder");
    assert_refused("[\"../camera.c\"]", 3, "../camera.c is outside");
    assert_refused("[\"outside/camera.c\"]", 3, "outside/camera.c is outside");
    assert_refused("[\"./robot.c\"]", 3, "lists ./robot.c, which is already in SM.path");
    assert_refused("[\"robot.h\"]", 3, "lists robot.h, which is already in SM.path");
    assert_refused("[\"camera.c\", \"folder.c/../camera.c\"]", 3, "the same file twice: camera.c and folder.c/../camera.c");
    assert_refused("[\"camera.c\", \"link.c\"]", 3, "the same file twice");
    assert_refused("[\"camera.c\", \"hard.c\"]", 3, "the same file twice");
    assert_refused("[\"lost.c\"]", 4, "lost.c does not exist, and SM.sources lists it");
    assert_refused("[\"dangling.h\"]", 4, "dangling.h is a link to a file that does not exist");
    assert_refused("[\"folder.c\"]", 4, "folder.c cannot be read");

    cs_tool_runner_put_file("broken.c", "void f(void) {\n");
    assert_refused("[\"broken.c\"]", 4, "broken.c:2: a brace, a parenthesis or a bracket is not closed");
}

/**
 * A file out of the folder is read with the option.
 */
static void test_allowed_outside(void) {
    put_listing(false, "[\"../camera.c\"]");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir work && mv machine.json work && echo 'CS_ACTION(move) {}' > camera.c"));
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" --allow-outside machine.json"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("work/robot.c"), "move"));
}

/**
 * Write a program in the old form: the header, the source and two listed files.
 */
static void put_old_program(void) {
    put_listing(true, "[\"camera.hpp\", \"camera.cpp\", \"wheels.cpp\"]");
    cs_tool_runner_put_file("robot.hpp", "#pragma once\n#include <string>\nvoid move() asm(\"move\");\nextern double speed;\nextern std::string text;\n");
    cs_tool_runner_put_file("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\n");
    cs_tool_runner_put_file("camera.hpp", "#pragma once\nint start() asm(\"start\"); // ready\n");
    cs_tool_runner_put_file("camera.cpp", "#include \"camera.hpp\"\n\nint start()\n{\n    return 1;\n}\n");
    cs_tool_runner_put_file("wheels.cpp", "#include <cmath>\n\nextern \"C\" int stop() { return 1; }\n");
}

/**
 * The conversion rewrites the listed files too, and gives each the #include that it lacks.
 */
static void test_conversion(void) {
    put_old_program();
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "move\told form\nstart\told form\nstop\told form\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert --dry-run machine.json"));
    assert_contains("output", "+++ camera.cpp\n@@ -1,6 +1,6 @@\n #include \"camera.hpp\"\n \n-int start()\n+CS_EVALUATION(start)\n {\n");
    assert_contains("camera.cpp", "int start()\n");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "converted robot.hpp: move\nconverted robot.cpp: move\nconverted camera.hpp: start\nconverted camera.cpp: start\nconverted wheels.cpp: stop\n");
    assert_file("robot.cpp", "#include \"robot.hpp\"\nCS_ACTION(move) {}\n");
    assert_file("camera.hpp", "#pragma once\n\n#include <corstate/corstate.h>\n\nCS_EVALUATION(start); // ready\n");
    assert_file("camera.cpp", "#include \"camera.hpp\"\n\nCS_EVALUATION(start)\n{\n    return 1;\n}\n");
    assert_file("wheels.cpp", "#include <cmath>\n#include <corstate/corstate.h>\n\nextern \"C\" CS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "nothing to convert\n");
}

/**
 * One function that cannot be converted, or one file that cannot be written, leaves all of them as they were.
 */
static void test_conversion_refused(void) {
    put_old_program();
    cs_tool_runner_put_file("wheels.cpp", "extern \"C\" bool stop() { return true; }\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cat *.hpp *.cpp > before"));
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("--convert machine.json"));
    assert_contains("errors", "wheels.cpp:1: stop cannot be converted, because of \"bool\"");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cat *.hpp *.cpp | cmp - before"));

    if (geteuid() == 0) {
        TEST_IGNORE_MESSAGE("root can write everything");
    }

    put_old_program();
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cat *.hpp *.cpp > before && chmod a-w wheels.cpp"));
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("--convert machine.json"));
    assert_contains("errors", "wheels.cpp cannot be written");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cat *.hpp *.cpp | cmp - before && test -z \"$(ls -A | grep '^\\.')\""));
}

/**
 * Run the tests of the key sources.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_creation);
    RUN_TEST(test_declared_only);
    RUN_TEST(test_empty_list);
    RUN_TEST(test_reasons);
    RUN_TEST(test_best_file);
    RUN_TEST(test_refused);
    RUN_TEST(test_allowed_outside);
    RUN_TEST(test_conversion);
    RUN_TEST(test_conversion_refused);

    return UNITY_END();
}
