/*
 * File: test_cs_generate.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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
 * Bug of version 1: with a path without folder, one byte too many was written. The sanitizers of a Debug build see it.
 */
static void test_path_without_folder(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("-f machine.json"));
    assert_contains("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n");
}

/**
 * Bug of version 1: a name was found in any longer one, in a comment or in a string.
 */
static void test_loose_names(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file(
        "robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\n#endif\n");
    cs_tool_runner_put_file("robot.c", "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("-f machine.json"));
    assert_file("robot.h",
                "#ifndef ROBOT_H\n#define ROBOT_H\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nvoid moveArm(void); /* not void move(void); */\n\nCS_ACTION(move);\n\n"
                "/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
    assert_file("robot.c",
                "#include \"robot.h\"\n\n/* STATE DEFINITION */\nconst char* text = \"void move(void);\";\n\nCS_ACTION(move) {}\n\n"
                "/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 1; }\n\nCS_EVALUATION(stop) { return 0; }\n");
}

/**
 * Bug of version 1: lines were cut at 255 characters, so a name after the cut or across it was lost.
 */
static void test_long_line(void) {
    char header[4096];

    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    snprintf(header, sizeof(header), "#ifndef ROBOT_H\n#define ROBOT_H\nint a%0241d; CS_ACTION(move); CS_EVALUATION(start); /* %0600d */ CS_EVALUATION(stop);\n#endif\n", 1, 2);
    cs_tool_runner_put_file("robot.h", header);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("-f machine.json"));
    assert_file("robot.h", header);
}

/**
 * Bug of version 1: exactly one transition named in and one named out were needed, against D3.
 */
static void test_final_transitions(void) {
    const char* start =
        "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {"
        "\"begin\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}";
    const char* finals =
        ", \"end1\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}"
        ", \"end2\": {\"id\": 2, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"stop\"}";
    char text[2048];

    snprintf(text, sizeof(text), "%s}, \"Variable\": {}}}}", start);
    cs_tool_runner_put_file("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("-f machine.json"));
    assert_contains("robot.c", "CS_EVALUATION(start) {");

    snprintf(text, sizeof(text), "%s%s}, \"Variable\": {}}}}", start, finals);
    cs_tool_runner_put_file("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("-f machine.json"));
    assert_contains("robot.c", "CS_EVALUATION(stop) { return 0; }\n");
}

/**
 * The C form of new files.
 */
static void test_new_c(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("robot.h",
                "#ifndef ROBOT_H\n#define ROBOT_H\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION "
                "*/\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
    assert_file("robot.c",
                "#include \"robot.h\"\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    assert_file("output", "created robot.h: move, start, stop\ncreated robot.c: move, start, stop\n");
    assert_file("errors", "");
}

/**
 * The C++ form of new files, for any C++ header or source.
 */
static void test_new_cpp(void) {
    const char* const headers[] = {"r.hpp", "r.hh", "r.hxx", "r.h", "r.h", "r.h"};
    const char* const sources[] = {"r.c", "r.c", "r.c", "r.cpp", "r.cc", "r.cxx"};

    for (int i = 0; i < 6; i++) {
        cs_tool_runner_put_machine(headers[i], sources[i], "move", "start", "stop");
        TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("rm -f r.*"));
        TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
        assert_contains(headers[i],
                        "\n\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start);\n\nCS_EVALUATION(stop);\n\n#endif\n");
        assert_contains(sources[i], "\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    }
}

/**
 * The header of the owner is completed in each section, and every line it had stays the same, in the same order.
 */
static void test_owner_header(void) {
    cs_tool_runner_put_machine("StateMachine.hpp", "StateMachine.cpp", "initCamera", "in", "validConfig");
    cs_tool_runner_put_file("StateMachine.hpp", OWNER_START OWNER_MIDDLE OWNER_END);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("StateMachine.hpp", OWNER_START "\nCS_ACTION(initCamera);\n" OWNER_MIDDLE "\nCS_EVALUATION(validConfig);\n" OWNER_END);
    assert_contains("output", "completed StateMachine.hpp: initCamera, validConfig\ncreated StateMachine.cpp: initCamera, in, validConfig\n");
}

/**
 * Running the command again changes nothing, not even the date of the files.
 */
static void test_idempotence(void) {
    cs_tool_runner_put_machine("StateMachine.hpp", "StateMachine.cpp", "initCamera", "in", "validConfig");
    cs_tool_runner_put_file("StateMachine.hpp", OWNER_START OWNER_MIDDLE OWNER_END);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ls -i S* > before; cat S* > text"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("output", "nothing to create\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ls -i S* | cmp - before && cat S* | cmp - text"));
}

/**
 * Without the comments of the sections, the header is completed before its #endif, outside of the block extern "C", and the
 * source at its end.
 */
static void test_no_sections(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file(
        "robot.h",
        "#ifndef ROBOT_H\n#define ROBOT_H\n#include \"corstate/corstate.h\"\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nCS_EVALUATION(start);\n#ifdef __cplusplus\n}\n#endif\n#endif // ROBOT_H\n");
    cs_tool_runner_put_file("robot.c", "#include <stdio.h>\n#include \"robot.h\"\nCS_EVALUATION(start)\n{\n    return 1;\n}");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("robot.h",
                "#ifndef ROBOT_H\n#define ROBOT_H\n#include \"corstate/corstate.h\"\n#ifdef __cplusplus\nextern \"C\" {\n#endif\nCS_EVALUATION(start);\n#ifdef __cplusplus\n}\n#endif\n\n"
                "/* STATE DEFINITION */\nCS_ACTION(move);\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop);\n\n#endif // ROBOT_H\n");
    assert_file("robot.c",
                "#include <stdio.h>\n#include \"robot.h\"\nCS_EVALUATION(start)\n{\n    return 1;\n}\n\n"
                "/* STATE DEFINITION */\nCS_ACTION(move) {}\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop) { return 0; }\n");
}

/**
 * An existing source gets the #include of the header when it lacks it, before its functions.
 */
static void test_missing_include(void) {
    cs_tool_runner_put_machine("robot.hpp", "robot.cpp", "move", "start", "stop");
    cs_tool_runner_put_file("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.cpp", "// my robot\n#include <vector>\n\n#ifdef DEBUG\n#include <iostream>\n#endif\n\n#include \"robot.hpp\"\n\nCS_EVALUATION(start) { return 1; }\n");
}

/**
 * The header is included by its path from the source, and the folders must exist.
 */
static void test_folders(void) {
    cs_tool_runner_put_machine("include/robot/robot.h", "./src/robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir -p include/robot src"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("src/robot.c", "#include \"../include/robot/robot.h\"\n");
}

/**
 * The paths start from the current folder, not from the one of the machine file.
 */
static void test_current_folder(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir machines && mv machine.json machines"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machines/machine.json"));
    TEST_ASSERT_NOT_NULL(cs_tool_runner_get_file("robot.h"));
    TEST_ASSERT_NULL(cs_tool_runner_get_file("machines/robot.h"));
}

/**
 * A function that the source already defines gets a declaration when the header has none, except in extern "C": the compiler
 * would refuse a declaration that is not.
 */
static void test_defined_in_source(void) {
    cs_tool_runner_put_machine("robot.hpp", "robot.cpp", "move", "start", "stop");
    cs_tool_runner_put_file("robot.cpp", "#include \"robot.hpp\"\n\nextern \"C\" CS_ACTION(move) {}\n\nCS_EVALUATION(start) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "stop\tmissing\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("output", "created robot.hpp: start, stop\ncompleted robot.cpp: stop\n");
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.hpp"), "move"));
}

/**
 * Only the file that uses the macros first includes the library: the header, or a source whose header is complete by hand.
 */
static void test_library_include(void) {
    const char* header = "void move(void) asm(\"" HOST_UNDERSCORE "cs_action_move\");\nint start(void) asm(\"" HOST_UNDERSCORE "cs_evaluation_start\");\nint stop(void) asm(\"" HOST_UNDERSCORE
                         "cs_evaluation_stop\");\n";

    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.h", "#include <corstate/corstate.h>\n");
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.c"), "corstate.h"));

    cs_tool_runner_put_file("robot.h", header);
    cs_tool_runner_put_file("robot.c", "");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("robot.h", header);
    assert_contains("robot.c", "#include \"robot.h\"\n#include <corstate/corstate.h>\n\n/* STATE DEFINITION */\nCS_ACTION(move) {}\n");

    cs_tool_runner_put_file("robot.c", "");
    cs_tool_runner_put_file("robot.h", "#include \"all.h\"\nCS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.c", "#include \"robot.h\"\n#include <corstate/corstate.h>\n");
}

/**
 * Check two files: each function that the library would not find is listed with its reason, and creating the missing ones
 * leaves them as they are and gives the same exit code.
 * @param is_cpp Whether the files are in C++.
 * @param header The content of the header.
 * @param source The content of the source.
 * @param output What the check prints, or an empty text when every function will be found.
 */
static void assert_check(bool is_cpp, const char* header, const char* source, const char* output) {
    const char* header_name = is_cpp ? "robot.hpp" : "robot.h";
    const char* source_name = is_cpp ? "robot.cpp" : "robot.c";
    int code = *output != '\0' ? 1 : 0;

    cs_tool_runner_put_machine(header_name, source_name, "move", "start", "stop");
    cs_tool_runner_put_file(header_name, header);
    cs_tool_runner_put_file(source_name, source);
    TEST_ASSERT_EQUAL_INT_MESSAGE(code, cs_tool_runner_run_tool("--check machine.json"), cs_tool_runner_get_file("output"));
    assert_file("output", output);

    TEST_ASSERT_EQUAL_INT(code, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_EQUAL_INT(code, strstr(cs_tool_runner_get_file("errors"), "will not load") != NULL);

    if (strstr(output, "missing") == NULL) {
        assert_file("output", "nothing to create\n");
        assert_file(header_name, header);
        assert_file(source_name, source);
    }
}

/**
 * Each reason in C++, on functions that the tool leaves to the user.
 */
static void test_reasons_cpp(void) {
    assert_check(true, "void cs_action_move();\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", "#include \"robot.hpp\"\nvoid cs_action_move() {}\nstatic CS_EVALUATION(start) { return 1; }\n",
                 "move\tneeds extern \"C\" or an asm label\nstart\tstatic\nstop\tmissing\n");
    assert_check(true, "inline CS_ACTION(move) {}\nCS_EVALUATION(start);\nstatic inline CS_EVALUATION(stop) { return 1; }\n", "#include \"robot.hpp\"\nCS_EVALUATION(start);\n",
                 "move\tinline\nstart\tdeclared but not defined\nstop\tstatic\n");
    assert_check(true, "CS_EVALUATION(move);\nCS_EVALUATION(start);\nCS_ACTION(stop);\n", "#include \"robot.hpp\"\nCS_EVALUATION(move) { return 1; }\nCS_EVALUATION(start) { return 1; }\n",
                 "move\twrong macro\nstop\twrong macro\n");
}

/**
 * Each reason in C, where the macros make a function exist even when it is inline.
 */
static void test_reasons_c(void) {
    assert_check(false, "CS_ACTION(move);\nCS_EVALUATION(stop);\n", "#include \"robot.h\"\nCS_ACTION(move);\nstatic CS_EVALUATION(start) { return 1; }\ninline CS_EVALUATION(stop) { return 1; }\n",
                 "move\tdeclared but not defined\nstart\tstatic\n");
    assert_check(false, "inline void cs_action_move(void) {}\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n",
                 "#include \"robot.h\"\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n", "move\tinline\n");
}

/**
 * A function under its plain name only, in any of the forms used before the macros, is told and never created twice.
 */
static void test_old_forms(void) {
    const char* all = "move\told form\nstart\told form\nstop\told form\n";

    assert_check(true, "void move() asm(\"move\");\nextern \"C\" int start();\nextern \"C\" {\nint stop();\n}\n",
                 "#include \"robot.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n", all);
    assert_contains("errors", "move is left to you, and the machine will not load: old form, see --convert\n");
    assert_check(false, "void move(void);\n", "int start(void) { return 1; }\nstatic int stop(void) { return 1; }\n", all);
    assert_check(true, "void moveRobot() asm(\"move\");\nEXPORT int start();\n#ifdef ROBOT\nint stop();\n#endif\n", "", all);
}

/**
 * What has the right symbol is accepted, with the macros or by hand, in the header or in the source.
 */
static void test_no_false_alarm(void) {
    const char* source = "#include \"robot.hpp\"\nCS_ACTION(move) {}\nCS_EVALUATION(start) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n";
    const char* plain = "#include \"robot.hpp\"\nvoid move() {}\nint start() { return 1; }\nint stop() { return 1; }\n";

    assert_check(true, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", source, "");
    assert_check(true, "extern \"C\" CS_ACTION(move);\nextern \"C\" {\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n}\n", source, "");
    assert_check(true, "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n", plain, "");
    assert_check(
        true, "void move() asm(\"" HOST_UNDERSCORE "cs_action_move\");\nint start() asm(\"" HOST_UNDERSCORE "cs_evaluation_start\");\nint stop() __asm__(\"" HOST_UNDERSCORE "cs_evaluation_stop\");\n",
        plain, "");
    assert_check(true, "namespace robot {\nCS_ACTION(move);\n}\nextern \"C\" int cs_evaluation_start();\nint myStop() asm(\"" HOST_UNDERSCORE "cs_evaluation_stop\");\n",
                 "#include \"robot.hpp\"\nnamespace robot {\nCS_ACTION(move) {}\n}\nint cs_evaluation_start() { return 1; }\nint myStop() { return 1; }\n", "");
    assert_check(true, "EXPORT void cs_action_move();\nBEGIN_C\nint cs_evaluation_start();\nint cs_evaluation_stop();\nEND_C\n",
                 "#include \"robot.hpp\"\nvoid cs_action_move() {}\nint cs_evaluation_start() { return 1; }\nint cs_evaluation_stop() { return 1; }\n", "");
    assert_check(false, "void cs_action_move(void);\nint cs_evaluation_start(void);\nCS_EVALUATION(stop);\n",
                 "#include \"robot.h\"\nvoid cs_action_move(void) {}\nint cs_evaluation_start(void) { return 1; }\nCS_EVALUATION(stop) { return 1; }\n", "");
}

/**
 * A plain definition has the symbol of the header only if the source includes it. A macro in the source needs nothing.
 */
static void test_header_not_included(void) {
    const char* header = "CS_ACTION(move);\nCS_EVALUATION(start);\nint myStop() asm(\"" HOST_UNDERSCORE "cs_evaluation_stop\");\n";

    assert_check(true, header, "CS_ACTION(move) {}\nint start() { return 1; }\nint myStop() { return 1; }\n", "start\told form\nstop\tneeds extern \"C\" or an asm label\n");
    assert_check(true, header, "#include \"all.hpp\"\nvoid move() {}\nint start() { return 1; }\nint myStop() { return 1; }\n", "");
}

/**
 * The missing functions are created even when others are left to the user, who is told in both modes.
 */
static void test_remaining(void) {
    cs_tool_runner_put_machine("robot.hpp", "robot.cpp", "move", "start", "stop");
    cs_tool_runner_put_file("robot.hpp", "void move();\nCS_EVALUATION(start);\n");
    cs_tool_runner_put_file("robot.cpp", "#include \"robot.hpp\"\nvoid move() {}\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "move\told form\nstart\tmissing\nstop\tmissing\n");

    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.cpp", "CS_EVALUATION(start) { return 0; }\n\nCS_EVALUATION(stop) { return 0; }\n");
    assert_contains("errors", "move is left to you, and the machine will not load: old form, see --convert\n");
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("errors"), "start"));
}

/**
 * A function that the header defines is not defined again in the source.
 */
static void test_defined_in_header(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.h", "#ifndef ROBOT_H\n#define ROBOT_H\nstatic inline CS_ACTION(move) {}\n#endif\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.c"), "move"));
}

/**
 * The newlines of Windows are kept, and used for what is added.
 */
static void test_windows_newlines(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.h", "#pragma once\r\n\r\n/* STATE DEFINITION */\r\n\r\n/* TRANSITION DEFINITION */\r\nCS_EVALUATION(start);\r\nCS_EVALUATION(stop);\r\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file(
        "robot.h",
        "#pragma once\r\n\r\n#include <corstate/corstate.h>\r\n\r\n/* STATE DEFINITION */\r\nCS_ACTION(move);\r\n\r\n/* TRANSITION DEFINITION */\r\nCS_EVALUATION(start);\r\nCS_EVALUATION(stop);\r\n");
}

/**
 * A file without a final newline gets one before what is added, also after a comment.
 */
static void test_no_final_newline(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.h", "CS_ACTION(move);\nCS_EVALUATION(start); // the end");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("robot.h", "#include <corstate/corstate.h>\n\nCS_ACTION(move);\nCS_EVALUATION(start); // the end\n\n/* TRANSITION DEFINITION */\nCS_EVALUATION(stop);\n");
}

/**
 * A file that cannot be written stays as it was, and so does the other one. No temporary file is left.
 */
static void test_read_only(void) {
    if (geteuid() == 0) {
        TEST_IGNORE_MESSAGE("root can write everything");
    }

    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("chmod a-w robot.c"));
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "robot.c cannot be written");
    assert_file("robot.c", "/* mine */\n");
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("test \"$(ls -A | tr '\\n' ' ')\" = 'errors machine.json output robot.c '"));
}

/**
 * A file that cannot be read safely stays as it was, and so does the other one.
 */
static void test_unsafe_file(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("robot.c", "void helper(void) {\n");
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "robot.c:2: ");
    assert_file("robot.c", "void helper(void) {\n");
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("--check machine.json"));
}

/**
 * The permissions of a file stay the same, and a link stays a link.
 */
static void test_permissions_and_link(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    cs_tool_runner_put_file("real.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("chmod 640 real.c && ln -s real.c robot.c"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("real.c", "/* mine */\n");
    assert_contains("real.c", "CS_EVALUATION(stop)");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("test -L robot.c && ls -l real.c | grep '^-rw-r-----'"));
}

/**
 * The check lists the missing functions, one on each line, and writes nothing.
 */
static void test_check(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "move\tmissing\nstart\tmissing\nstop\tmissing\n");
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.c"));

    cs_tool_runner_put_file("robot.h", "CS_ACTION(move);\nCS_EVALUATION(start);\nCS_EVALUATION(stop);\n");
    cs_tool_runner_put_file("robot.c", "#include \"robot.h\"\nCS_ACTION(move) {}\nCS_EVALUATION(stop) { return 1; }\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "start\tmissing\n");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "");
}

/**
 * The file is read as the library reads it, and refused for the same reasons, with its message.
 */
static void test_refused_machines(void) {
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("missing.json"));
    assert_contains("errors", "missing.json");

    cs_tool_runner_put_file("machine.json", "[]");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "SM.StateMachine");

    cs_tool_runner_put_file("machine.json",
                            "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"State\": {\"s\": {\"id\": 1, \"action\": \"move\", \"parent\": 9}}, "
                            "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("--check machine.json"));
    assert_contains("errors", "parent 9");
    TEST_ASSERT_NULL(cs_tool_runner_get_file("robot.h"));
}

/**
 * Names and paths that the library does not check, but that the tool cannot use, are refused.
 */
static void test_refused_names(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "int", "main", "while");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "\"int\"");
    assert_contains("errors", "\"main\"");
    assert_contains("errors", "\"while\"");

    cs_tool_runner_put_machine("robot.hpp", "robot.cpp", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("machine.json"));
    cs_tool_runner_put_machine("robot.h", "robot.c", "delete", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));

    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "move", "stop");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "move is used both as an action and as an evaluation");
}

/**
 * Check that a machine is refused because of its paths, whatever the mode, and that nothing is written.
 * @param header The path to the header.
 * @param source The path to the source.
 * @param options The options.
 * @param mention What the message must contain.
 */
static void assert_refused_paths(const char* header, const char* source, const char* options, const char* mention) {
    char arguments[256];

    cs_tool_runner_put_machine(header, source, "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("find .. ! -name before | sort > ../before"));
    snprintf(arguments, sizeof(arguments), "%s machine.json", options);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cs_tool_runner_run_tool(arguments), header);
    assert_contains("errors", mention);
    snprintf(arguments, sizeof(arguments), "--check %s machine.json", options);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cs_tool_runner_run_tool(arguments), header);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("find .. ! -name before | sort | cmp - ../before"));
}

/**
 * Only a header and a source of C or C++ are ever completed: a machine that somebody sent cannot name .bashrc.
 */
static void test_refused_extensions(void) {
    const char* const headers[] = {"robot.hpp", "robot.hpp", "robot", "robot.txt", "robot.c", ".h/robot", "robot.hpp", "robot.hpp.sh"};
    const char* const sources[] = {".bashrc", "Makefile", "robot.cpp", "robot.cpp", "robot.c", "robot.cpp", "robot.hpp", "robot.cpp"};

    for (size_t i = 0; i < sizeof(headers) / sizeof(headers[0]); i++) {
        assert_refused_paths(headers[i], sources[i], "", "must be a header");
        assert_refused_paths(headers[i], sources[i], "--allow-outside", "must be a header");
    }
}

/**
 * A path that leads out of the current folder, by itself or through a link, is refused unless the user allows it.
 */
static void test_outside(void) {
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir -p work home && ln -s ../home work/linked && ln -s ../home/robot.c work/robot.c && touch home/robot.c"));

    assert_refused_paths("../robot.h", "robot2.c", "", "../robot.h is outside of the current folder. If you trust this machine, allow it with --allow-outside");
    assert_refused_paths("robot.h", "/tmp/corstate_robot.c", "", "/tmp/corstate_robot.c is outside");
    assert_refused_paths("a/../../robot.h", "robot2.c", "", "outside");
    assert_refused_paths("none/../robot.h", "robot2.c", "", "outside");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cp machine.json work"));
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cp machine.json work/link.json"));
    cs_tool_runner_put_machine("robot.h", "linked/other.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cp machine.json work/folder.json"));
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" link.json"));
    assert_contains("errors", "robot.c is outside");
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" folder.json"));
    assert_contains("errors", "linked/other.c is outside");
    assert_file("home/robot.c", "");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" --allow-outside folder.json"));
    assert_contains("home/other.c", "CS_ACTION(move) {}");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("cd work && \"" CS_TOOL_PATH "\" --check --allow-outside folder.json"));
}

/**
 * Parts "." and "..", and links, are accepted as long as they stay in the current folder.
 */
static void test_inside(void) {
    cs_tool_runner_put_machine("./include/../robot.h", "source/robot.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("mkdir include real && ln -s real source"));
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("robot.h", "CS_ACTION(move);");
    assert_contains("real/robot.c", "CS_ACTION(move) {}");
}

/**
 * The header and the source must be two files, also through a link or a second name. A link that leads nowhere is not replaced.
 */
static void test_same_file(void) {
    cs_tool_runner_put_file("robot.c", "/* mine */\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("ln -s robot.c soft.h && ln robot.c hard.h && ln -s nowhere.c lost.c"));
    assert_refused_paths("soft.h", "robot.c", "", "two different files");
    assert_refused_paths("hard.h", "./robot.c", "", "two different files");
    assert_file("robot.c", "/* mine */\n");

    cs_tool_runner_put_machine("robot.h", "lost.c", "move", "start", "stop");
    TEST_ASSERT_EQUAL_INT(4, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "lost.c is a link to a file that does not exist");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("test -L lost.c && test ! -e nowhere.c && test ! -e robot.h"));
}

/**
 * A variable with the name of a function of the machine is left to the user, as both cannot exist.
 */
static void test_variable_named_as_function(void) {
    const char* machine =
        "{\"SM\": {\"path\": [\"robot.h\", \"robot.c\"], \"StateMachine\": {\"Variable\": {\"move\": true, \"start\": false%s}, \"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, "
        "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}";
    char text[1024];

    snprintf(text, sizeof(text), machine, "");
    cs_tool_runner_put_file("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "the variable move is left to you: a function of the machine has this name");
    assert_contains("errors", "the variable start is left to you");
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.h"), "bool"));

    snprintf(text, sizeof(text), machine, ", \"move\": false");
    cs_tool_runner_put_file("machine.json", text);
    TEST_ASSERT_EQUAL_INT(3, cs_tool_runner_run_tool("machine.json"));
    assert_contains("errors", "the key \"move\" twice");
}

/**
 * A function named several times is created once.
 */
static void test_shared_function(void) {
    cs_tool_runner_put_machine("robot.h", "robot.c", "move", "always", "always");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("output", "created robot.h: move, always\ncreated robot.c: move, always\n");
}

/**
 * Write a machine with variables of every type.
 * @param header The path to the header.
 * @param source The path to the source.
 */
static void put_variables(const char* header, const char* source) {
    char text[2048];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"%s\", \"%s\"], \"StateMachine\": {\"Variable\": {\"debug\": true, \"config_path\": \"a\\\\b\\\"\\n\", \"speed\": 0, \"list\": []}, "
             "\"State\": {\"s\": {\"id\": 1, \"action\": \"move\"}}, \"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"start\"}}}}}",
             header, source);
    cs_tool_runner_put_file("machine.json", text);
}

/**
 * Only a variable whose type is certain is created: true or false, and a text in C++. The others are told to the user.
 */
static void test_variables(void) {
    put_variables("robot.hpp", "robot.cpp");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains(
        "robot.hpp",
        "#include <string>\n#include <corstate/corstate.h>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\nextern std::string config_path;\n\nextern int speed;\n\n/* STATE DEFINITION */\n");
    assert_contains("robot.cpp", "/* VARIABLE DEFINITION */\nbool debug = true;\n\nstd::string config_path = \"a\\\\b\\\"\\012\";\n\nint speed = 0;\n\n/* STATE DEFINITION */\n");
    assert_contains("errors", "variable list is left to you: its value does not tell its type");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "list\tvariable\n");

    put_variables("robot.h", "robot.c");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_contains(
        "robot.h",
        "#include <stdbool.h>\n#include <corstate/corstate.h>\n\n/* VARIABLE DEFINITION */\nextern bool debug;\n\nextern const char* config_path;\n\nextern int speed;\n\n/* STATE DEFINITION */\n");
    assert_contains("robot.h", "extern const char* config_path;\n");
    assert_contains("robot.c", "const char* config_path = \"a\\\\b\\\"\\012\";\n");
}

/**
 * Create a variable from a value, alone in its machine.
 * @param value The value in the file.
 * @param definition What the source must contain, or NULL when the variable is left to the user.
 * @param note What the user must be told, or NULL.
 */
static void assert_variable(const char* value, const char* definition, const char* note) {
    char text[1024];

    snprintf(text, sizeof(text),
             "{\"SM\": {\"path\": [\"v.h\", \"v.c\"], \"StateMachine\": {\"Variable\": {\"value\": %s}, \"State\": {}, \"Transition\": {\"in\": {\"id\": 0, "
             "\"id_in\": \"inf\", \"id_out\": \"inf\", \"evaluation\": \"start\"}}}}}",
             value);
    cs_tool_runner_put_file("machine.json", text);
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_command("rm -f v.h v.c"));
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "start\tmissing\nvalue\tvariable\n");
    assert_file("errors", "");

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_EQUAL_INT(definition != NULL, strstr(cs_tool_runner_get_file("v.h"), "value;") != NULL);
    if (definition != NULL) {
        assert_contains("v.c", definition);
        assert_file("errors", "");
    } else {
        assert_contains("errors", note);
    }

    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", definition != NULL ? "" : "value\tvariable\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    assert_file("output", "nothing to create\n");
}

/**
 * Only the value of a number gives the type of its variable, and what no type holds exactly is left to the user.
 */
static void test_variable_types(void) {
    assert_variable("1.0", "\nint value = 1;\n", NULL);
    assert_variable("1e2", "\nint value = 100;\n", NULL);
    assert_variable("-0", "\nint value = 0;\n", NULL);
    assert_variable("2147483647", "\nint value = 2147483647;\n", NULL);
    assert_variable("-2147483648", "\nint value = -2147483648;\n", NULL);
    assert_variable("0.5", "\ndouble value = 0.5;\n", NULL);
    assert_variable("-0.1", "\ndouble value = -0.1;\n", NULL);
    assert_variable("0.30000000000000004", "\ndouble value = 0.30000000000000004;\n", NULL);
    assert_variable("2147483647.5", "\ndouble value = 2147483647.5;\n", NULL);
    assert_variable("1.25e-7", "\ndouble value = 1.25e-07;\n", NULL);
    assert_variable("true", "\nbool value = true;\n", NULL);
    assert_variable("\"\"", "\nconst char* value = \"\";\n", NULL);

    assert_variable("2147483648", NULL, "note: the variable value is left to you: its value is a whole number too large for an int\n");
    assert_variable("-2147483649", NULL, "too large for an int");
    assert_variable("3000000000", NULL, "too large for an int");
    assert_variable("1e30", NULL, "too large for an int");
    assert_variable("1e400", NULL, "too large for a double");
    assert_variable("-1e400", NULL, "too large for a double");
    assert_variable("null", NULL, "does not tell its type");
    assert_variable("[]", NULL, "does not tell its type");
    assert_variable("{}", NULL, "does not tell its type");
}

/**
 * A name that no variable can have is told, and never listed: the code cannot answer it.
 */
static void test_variable_names(void) {
    cs_tool_runner_put_file("machine.json",
                            "{\"SM\": {\"path\": [\"v.h\", \"v.c\"], \"StateMachine\": {\"Variable\": {\"my var\": 1, \"int\": 1, \"start\": 1, \"SPEED\": 1}, \"State\": {}, "
                            "\"Transition\": {\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": \"inf\", \"evaluation\": \"start\"}}}}}");
    cs_tool_runner_put_file("v.h", "#define SPEED 3\n");
    TEST_ASSERT_EQUAL_INT(1, cs_tool_runner_run_tool("--check machine.json"));
    assert_file("output", "start\tmissing\n");
    assert_contains("errors", "the variable \"my var\" is left to you: this is not a name for a variable");
    assert_contains("errors", "the variable \"int\" is left to you");
    assert_contains("errors", "the variable start is left to you: a function of the machine has this name");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("v.c"), " = "));
}

/**
 * A variable that one of the files already has is never created, whatever its type.
 */
static void test_existing_variables(void) {
    put_variables("robot.hpp", "robot.cpp");
    cs_tool_runner_put_file("robot.hpp", "#ifndef R\n#define R\n#include <string>\nextern const std::string config_path;\n#endif\n");
    cs_tool_runner_put_file("robot.cpp", "#include \"robot.hpp\"\nstatic int debug = 3;\nfloat speed;\n");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("machine.json"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.hpp"), "debug"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("robot.cpp"), "config_path"));
    TEST_ASSERT_NULL(strstr(cs_tool_runner_get_file("errors"), "speed"));
}

/**
 * The command line: help and version, and a message for anything wrong.
 */
static void test_command_line(void) {
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--help"));
    assert_contains("output", "Exit codes:");
    assert_contains("output", "--check");
    assert_contains("output", "--convert");
    assert_contains("output", "\"sources\"");
    assert_contains("output", "the word variable");
    assert_contains("output", "  old form ");
    assert_contains("output", "--system linux or --system macos");
    assert_contains("output", "  label of another system ");
    assert_contains("output", "  wrong macro ");
    assert_contains("output", "  needs extern \"C\" or an asm label ");
    TEST_ASSERT_EQUAL_INT(0, cs_tool_runner_run_tool("--version"));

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
        TEST_ASSERT_EQUAL_INT(2, cs_tool_runner_run_tool(wrong[i]));
        assert_contains("errors", "Usage:");
        assert_file("output", "");
    }
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_path_without_folder);
    RUN_TEST(test_loose_names);
    RUN_TEST(test_long_line);
    RUN_TEST(test_final_transitions);
    RUN_TEST(test_new_c);
    RUN_TEST(test_new_cpp);
    RUN_TEST(test_owner_header);
    RUN_TEST(test_idempotence);
    RUN_TEST(test_no_sections);
    RUN_TEST(test_missing_include);
    RUN_TEST(test_folders);
    RUN_TEST(test_current_folder);
    RUN_TEST(test_defined_in_source);
    RUN_TEST(test_library_include);
    RUN_TEST(test_reasons_cpp);
    RUN_TEST(test_reasons_c);
    RUN_TEST(test_old_forms);
    RUN_TEST(test_no_false_alarm);
    RUN_TEST(test_header_not_included);
    RUN_TEST(test_remaining);
    RUN_TEST(test_defined_in_header);
    RUN_TEST(test_windows_newlines);
    RUN_TEST(test_no_final_newline);
    RUN_TEST(test_read_only);
    RUN_TEST(test_unsafe_file);
    RUN_TEST(test_permissions_and_link);
    RUN_TEST(test_check);
    RUN_TEST(test_refused_machines);
    RUN_TEST(test_refused_names);
    RUN_TEST(test_refused_extensions);
    RUN_TEST(test_outside);
    RUN_TEST(test_inside);
    RUN_TEST(test_same_file);
    RUN_TEST(test_variable_named_as_function);
    RUN_TEST(test_shared_function);
    RUN_TEST(test_variables);
    RUN_TEST(test_variable_types);
    RUN_TEST(test_variable_names);
    RUN_TEST(test_existing_variables);
    RUN_TEST(test_command_line);

    return UNITY_END();
}
