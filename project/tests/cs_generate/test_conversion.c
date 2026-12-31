/*
 * File: test_conversion.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include "cs_generate/tool_runner.h"
#include "unity.h"

/* A header and a source as the owner of the robot writes them, before the macros and after the conversion: only the lines between
 * the constants change. */
#define HEADER_START             \
    "#ifndef STATEMACHINE_HPP\n" \
    "#define STATEMACHINE_HPP\n" \
    "\n"                         \
    "#include <iostream>\n"      \
    "#include \"Camera.hpp\"\n"
#define HEADER_VARIABLES                        \
    "\n"                                        \
    "class Tracker {\n"                         \
    "    void readConfig();   // another one\n" \
    "};\n"                                      \
    "\n"                                        \
    "/* VARIABLE DEFINITION */\n"               \
    "extern std::string config_path;\n"         \
    "\n"                                        \
    "/* STATE DEFINITION */\n"
#define HEADER_END                       \
    "int helper(int value);\n"           \
    "void unnamed() asm(\"unnamed\");\n" \
    "\n"                                 \
    "#endif\n"
#define OLD_HEADER                                             \
    HEADER_START HEADER_VARIABLES                              \
        "void readConfig() asm(\"readConfig\");\n"             \
        "\n"                                                   \
        "/* TRANSITION DEFINITION */\n"                        \
        "int  in ( ) asm( \"in\" ) ;\t// void readConfig();\n" \
        "extern \"C\" int validConfig(void);\n" HEADER_END
#define NEW_HEADER                                                   \
    HEADER_START "#include <corstate/corstate.h>\n" HEADER_VARIABLES \
                 "CS_ACTION(readConfig);\n"                          \
                 "\n"                                                \
                 "/* TRANSITION DEFINITION */\n"                     \
                 "CS_EVALUATION(in) ;\t// void readConfig();\n"      \
                 "extern \"C\" CS_EVALUATION(validConfig);\n" HEADER_END
#define SOURCE_START                     \
    "#include \"StateMachine.hpp\"\n"    \
    "\n"                                 \
    "std::string config_path = \"a\";\n" \
    "\n"
#define SOURCE_END "int helper(int value) { return value; }"
#define OLD_SOURCE                                                                \
    SOURCE_START                                                                  \
    "void readConfig() {\n    std::cout << \"void readConfig() {\"; in();\n}\n\n" \
    "int\nin(void)   // first\n{\n\treturn 1;\n}\n\n"                             \
    "int validConfig()\n{ return in(); }\n" SOURCE_END
#define NEW_SOURCE                                                                    \
    SOURCE_START                                                                      \
    "CS_ACTION(readConfig) {\n    std::cout << \"void readConfig() {\"; in();\n}\n\n" \
    "CS_EVALUATION(in)   // first\n{\n\treturn 1;\n}\n\n"                             \
    "CS_EVALUATION(validConfig)\n{ return in(); }\n" SOURCE_END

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
 * Write the machine and the files of the owner, in the old form.
 */
static void put_owner(void) {
    cs_tool_runner_put_machine("StateMachine.hpp", "StateMachine.cpp", "readConfig", "in", "validConfig");
    cs_tool_runner_put_file("StateMachine.hpp", OLD_HEADER);
    cs_tool_runner_put_file("StateMachine.cpp", OLD_SOURCE);
}

/**
 * Convert a header and a source in C.
 * @param header The content of the header.
 * @param source The content of the source.
 * @return The exit code.
 */
static int convert_c(const char* header, const char* source) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.h", header);
    cs_tool_runner_put_file("robot.c", source);

    return cs_tool_runner_run_tool("--convert machine.json");
}

/**
 * The declarators of the functions of the machine change in both files, and not another byte, except the #include of the library.
 * Converting again changes nothing.
 */
static void test_owner(void) {
    put_owner();
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "readConfig\told form\nin\told form\nvalidConfig\told form\n");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "converted StateMachine.hpp: readConfig, in, validConfig\nconverted StateMachine.cpp: readConfig, in, validConfig\n");
    assert_file("StateMachine.hpp", NEW_HEADER);
    assert_file("StateMachine.cpp", NEW_SOURCE);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ls -i S* > before"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "nothing to convert\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ls -i S* | cmp - before"));
    assert_file("StateMachine.hpp", NEW_HEADER);
    assert_file("StateMachine.cpp", NEW_SOURCE);
}

/**
 * The dry run writes nothing, and what it prints is a diff: patch makes the same files of it.
 */
static void test_dry_run(void) {
    put_owner();
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert --dry-run machine.json"));
    assert_file("StateMachine.hpp", OLD_HEADER);
    assert_file("StateMachine.cpp", OLD_SOURCE);
    assert_contains("output", "--- StateMachine.hpp\n+++ StateMachine.hpp\n@@ -3,6 +3,7 @@\n \n #include <iostream>\n #include \"Camera.hpp\"\n+#include <corstate/corstate.h>\n \n");
    assert_contains("output", "\n-void readConfig() asm(\"readConfig\");\n+CS_ACTION(readConfig);\n");

    if (cs_tool_runner_run_command("command -v patch") != 0) {
        TEST_IGNORE_MESSAGE("patch is not installed");
    }
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("\"" CS_TOOL_PATH "\" --convert --dry-run machine.json > changes; patch -s -p0 < changes"));
    assert_file("StateMachine.hpp", NEW_HEADER);
    assert_file("StateMachine.cpp", NEW_SOURCE);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--convert --dry-run machine.json"));
    assert_file("output", "");
}

/**
 * The newlines of Windows, a missing final newline, conditions and declarations written twice are kept.
 */
static void test_shapes(void) {
    TEST_ASSERT_EQUAL_INT(0, convert_c("#pragma once\r\nvoid move(void);\r\nint start(void);\r\nint stop(void);\r\n",
                                       "#include \"robot.h\"\r\nvoid move(void) {}\r\nint start(void) { return 1; }\r\nint stop(void) { return 1; }"));
    assert_file("robot.h", "#pragma once\r\n\r\n#include <corstate/corstate.h>\r\n\r\nCS_ACTION(move);\r\nCS_EVALUATION(start);\r\nCS_EVALUATION(stop);\r\n");
    assert_file("robot.c", "#include \"robot.h\"\r\nCS_ACTION(move) {}\r\nCS_EVALUATION(start) { return 1; }\r\nCS_EVALUATION(stop) { return 1; }");

    TEST_ASSERT_EQUAL_INT(0, convert_c("#ifdef A\nvoid move(void);\n#else\nextern void move ( void );\n#endif\nint start(void); int start(void); int stop();\n",
                                       "void move(void) {}int start(void) { return 1; }\nint stop() { return 1; }\n"));
    assert_file("robot.h", "#include <corstate/corstate.h>\n\n#ifdef A\nCS_ACTION(move);\n#else\nextern CS_ACTION(move);\n#endif\nCS_EVALUATION(start); CS_EVALUATION(start); CS_EVALUATION(stop);\n");
    assert_file("robot.c", "#include <corstate/corstate.h>\n\nCS_ACTION(move) {}CS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n");
}

/**
 * A file that is half converted is finished, and what is written by hand with the right symbol is not changed.
 */
static void test_half_converted(void) {
    TEST_ASSERT_EQUAL_INT(0, convert_c("#include <corstate/corstate.h>\nCS_ACTION(move);\nint start(void);\nint cs_evaluation_stop(void);\n",
                                       "#include \"robot.h\"\nvoid move(void) {}\nCS_EVALUATION(start) { return 1; }\nint cs_evaluation_stop(void) { return 1; }\n"));
    assert_file("robot.h", "#include <corstate/corstate.h>\nCS_ACTION(move);\nCS_EVALUATION(start);\nint cs_evaluation_stop(void);\n");
    assert_file("robot.c", "#include \"robot.h\"\nCS_ACTION(move) {}\nCS_EVALUATION(start) { return 1; }\nint cs_evaluation_stop(void) { return 1; }\n");
}

/**
 * Check that a line cannot be converted, that the message gives it, and that neither file changes, not even for the others.
 * @param line A line of C with one of the functions.
 * @param word The word that prevents the conversion.
 */
static void assert_refused(const char* line, const char* word) {
    const char* header = "void move(void);\n";
    char source[512];
    char mention[128];

    snprintf(source, sizeof(source), "#include \"robot.h\"\n\n%s\n", line);
    snprintf(mention, sizeof(mention), "robot.c:3: start cannot be converted, because of \"%s\"", word);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, convert_c(header, source), line);
    assert_contains("errors", mention);
    assert_file("output", "");
    assert_file("robot.h", header);
    assert_file("robot.c", source);
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("--convert --dry-run machine.json"));
    assert_file("output", "");
}

/**
 * What a macro cannot write is refused with its line.
 */
static void test_refused(void) {
    assert_refused("bool start(void) { return true; }", "bool");
    assert_refused("void start(void) {}", "void");
    assert_refused("static int start(void) { return 1; }", "static");
    assert_refused("inline int start(void) { return 1; }", "inline");
    assert_refused("EXPORT int start(void);", "EXPORT");
    assert_refused("int start(int a) { return a; }", "int");
    assert_refused("int start(void), other(void);", ",");
    assert_refused("int a, start(void);", "a");
    assert_refused("int* start(void);", "*");
    assert_refused("int start(void) __attribute__((cold));", "__attribute__");
    assert_refused("int begin(void) asm(\"start\");", "begin");
    assert_refused("int start(void) asm(\"begin\");", "\"begin\"");
    assert_refused("int /* the first */ start(void);", "/* the first */");
    assert_refused("int start(void) /* the first */ asm(\"start\");", "asm");
    assert_refused("int start(void) = 0;", "=");
}

/**
 * A name that no function can have in the language is refused, as in the other modes, and so is a file outside of the folder.
 */
static void test_refused_machines(void) {
    cs_tool_runner_put_machine("robot.hpp", "robot.cpp", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("--convert machine.json"));
    assert_contains("errors", "\"delete\" cannot be the name of a C++ function");

    cs_tool_runner_put_machine("../robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("--convert machine.json"));
    assert_contains("errors", "--allow-outside");
}

/**
 * What the library would still not find is told, but the rest is converted.
 */
static void test_remaining(void) {
    TEST_ASSERT_EQUAL_INT(1, convert_c("void move(void);\nCS_ACTION(start);\n", "#include \"robot.h\"\nvoid move(void) {}\n"));
    assert_contains("robot.h", "CS_ACTION(move);\nCS_ACTION(start);\n");
    assert_contains("robot.c", "CS_ACTION(move) {}\n");
    assert_contains("errors", "start is left to you, and the machine will not load: wrong macro\n");
    assert_contains("errors", "stop is left to you, and the machine will not load: missing\n");
}

/**
 * Files that do not exist are not created.
 */
static void test_no_files(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--convert machine.json"));
    assert_file("output", "nothing to convert\n");
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.c"));
}

/**
 * Run the tests of the conversion.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_owner);
    RUN_TEST(test_dry_run);
    RUN_TEST(test_shapes);
    RUN_TEST(test_half_converted);
    RUN_TEST(test_refused);
    RUN_TEST(test_refused_machines);
    RUN_TEST(test_remaining);
    RUN_TEST(test_no_files);

    return UNITY_END();
}
