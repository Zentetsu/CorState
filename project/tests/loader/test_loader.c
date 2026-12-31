/*
 * File: test_loader.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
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

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "corstate/corstate.h"
#include "loader/loader.h"
#include "support/support.h"
#include "unity.h"

#define MACHINE(states, transitions) "{\"SM\": {\"path\": [\"written.h\", \"written.c\"], \"StateMachine\": {\"State\": {" states "}, \"Transition\": {" transitions "}}}}"
#define IDLE "\"idle\": {\"id\": 1, \"action\": \"loaderAction\", \"encapsulation\": false}"
#define START "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"loaderEvaluation\"}"
#define END "\"out\": {\"id\": 1, \"id_in\": 1, \"id_out\": \"inf\", \"evaluation\": \"loaderEvaluation\"}"

static cs_state_machine_t* sm = NULL;
static const char* path = NULL;

/**
 * Create a machine before each test.
 */
void setUp(void) { sm = cs_create_state_machine("loader"); }

/**
 * Free the machine and remove the file after each test.
 */
void tearDown(void) {
    cs_free_state_machine(&sm);

    if (path != NULL) {
        remove(path);
        path = NULL;
    }
}

/**
 * The action that the files name.
 */
CS_ACTION(loaderAction) { cs_support_add_to_log("action"); }

/**
 * The evaluation that the files name.
 * @return 1, always true.
 */
CS_EVALUATION(loaderEvaluation) { return 1; }

/**
 * Write a file and load it.
 * @param text The content of the file.
 * @return The error code.
 */
static cs_err_t load(const char* text) {
    path = cs_support_write_file(text);

    return cs_load_json_file(sm, path, false);
}

/**
 * Check that a file is refused, with a message, and that the machine is left empty.
 * @param error The error code expected.
 * @param mention What the message must contain.
 * @param text The content of the file.
 */
static void assert_refused(cs_err_t error, const char* mention, const char* text) {
    TEST_ASSERT_EQUAL_HEX(error, load(text));
    TEST_ASSERT_EQUAL_HEX(error, cs_get_error(sm)->code);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(cs_get_error(sm)->message, mention), cs_get_error(sm)->message);
    TEST_ASSERT_EQUAL_INT(0, cs_dictionary_get_size(sm->states));
    TEST_ASSERT_EQUAL_INT(0, cs_dictionary_get_size(sm->transitions));
    TEST_ASSERT_NULL(sm->data);
    TEST_ASSERT_FALSE(sm->ready);
}

/**
 * A right file is loaded with every key, and the machine is ready.
 */
static void test_load(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(MACHINE("\"work\": {\"id\": 2, \"action\": \"loaderAction\", \"encapsulation\": true}, "
                                                  "\"step\": {\"id\": 1, \"action\": \"loaderAction\", \"encapsulation\": false, \"parent\": 2}",
                                                  START ", \"stop\": {\"id\": 7, \"id_in\": 2, \"id_out\": \"inf\", \"interrupt\": true, \"evaluation\": \"loaderEvaluation\"}")));
    TEST_ASSERT_TRUE(sm->ready);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);

    const cs_state_t* state = cs_state_machine_find_state(sm, 1);
    TEST_ASSERT_EQUAL_STRING("step", state->name);
    TEST_ASSERT_EQUAL_INT(2, state->parent_id);
    TEST_ASSERT_EQUAL_INT(0, state->encapsulated_module);
    TEST_ASSERT_TRUE(state->action == loaderAction);
    TEST_ASSERT_EQUAL_INT(1, cs_state_machine_find_state(sm, 2)->encapsulated_module);

    const cs_transition_t* transition = (const cs_transition_t*)cs_dictionary_get_by_index(sm->transitions, 1);
    TEST_ASSERT_EQUAL_INT(7, transition->id);
    TEST_ASSERT_EQUAL_INT(2, transition->id_in);
    TEST_ASSERT_EQUAL_INT(CS_FINAL, transition->id_out);
    TEST_ASSERT_TRUE(transition->interrupt);
    TEST_ASSERT_TRUE(transition->evaluation == loaderEvaluation);
}

/**
 * The transitions keep the order of the file, not the order of their IDs (B4).
 */
static void test_file_order(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(MACHINE(IDLE, END ", " START)));
    TEST_ASSERT_EQUAL_INT(1, cs_get_tr_id((const cs_transition_t*)cs_dictionary_get_by_index(sm->transitions, 0)));
    TEST_ASSERT_EQUAL_INT(0, cs_get_tr_id((const cs_transition_t*)cs_dictionary_get_by_index(sm->transitions, 1)));
}

/**
 * Every missing name is listed, once each (B13).
 */
static void test_missing_functions(void) {
    assert_refused(CS_ERR_MISSING_FUNCTION, "functions not found: noAction (cs_action_noAction), noEvaluation (cs_evaluation_noEvaluation), noOther (cs_evaluation_noOther); ",
                   MACHINE("\"a\": {\"id\": 1, \"action\": \"noAction\", \"encapsulation\": false}, \"b\": {\"id\": 2, \"action\": \"noAction\", \"encapsulation\": false}",
                           "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"noEvaluation\"}, "
                           "\"go\": {\"id\": 1, \"id_in\": 1, \"id_out\": 2, \"evaluation\": \"loaderEvaluation\"}, "
                           "\"out\": {\"id\": 2, \"id_in\": 2, \"id_out\": \"inf\", \"evaluation\": \"noOther\"}"));
}

/**
 * Loading writes no file, even when functions are missing (B20): neither the machine, nor the files it names.
 */
static void test_nothing_written(void) {
    const char* text = MACHINE("\"a\": {\"id\": 1, \"action\": \"noAction\", \"encapsulation\": false}", START);
    char content[1024] = "";

    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, load(text));

    FILE* file = fopen(path, "r");
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_size_t(strlen(text), fread(content, 1, sizeof(content) - 1, file));
    fclose(file);
    TEST_ASSERT_EQUAL_STRING(text, content);
    TEST_ASSERT_NOT_EQUAL_INT(0, access("written.h", F_OK));
    TEST_ASSERT_NOT_EQUAL_INT(0, access("written.c", F_OK));
}

/**
 * A file that is missing, a folder and no name at all are refused.
 */
static void test_unreadable_file(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_READ, cs_load_json_file(sm, CS_TEST_OUTPUT_DIR "/missing.json", false));
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "missing.json"));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_READ, cs_load_json_file(sm, CS_TEST_OUTPUT_DIR, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_ARGUMENT, cs_load_json_file(sm, NULL, false));
}

/**
 * A text that is empty, cut, or followed by something else is not JSON.
 */
static void test_invalid_json(void) {
    assert_refused(CS_ERR_INVALID_JSON, "JSON", "");
    assert_refused(CS_ERR_INVALID_JSON, "JSON", "{\"SM\": ");
    assert_refused(CS_ERR_INVALID_JSON, "JSON", MACHINE(IDLE, START) " more");
}

/**
 * JSON that is not a machine is refused.
 */
static void test_invalid_format(void) {
    assert_refused(CS_ERR_INVALID_FORMAT, "SM.StateMachine", "[]");
    assert_refused(CS_ERR_INVALID_FORMAT, "SM.StateMachine", "{\"SM\": {\"StateMachine\": {\"State\": {}}}}");
    assert_refused(CS_ERR_INVALID_FORMAT, "a", MACHINE("\"a\": {\"id\": 1, \"encapsulation\": false}", START));
    assert_refused(CS_ERR_INVALID_FORMAT, "a", MACHINE("\"a\": {\"id\": 1, \"action\": \"loaderAction\", \"encapsulation\": \"no\"}", START));
    assert_refused(CS_ERR_INVALID_FORMAT, "in", MACHINE(IDLE, "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1}"));
    assert_refused(CS_ERR_INVALID_FORMAT, "in", MACHINE(IDLE, "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"loaderEvaluation\", \"interrupt\": 1}"));
}

/**
 * IDs and ends that are not whole numbers in the limits are refused, and never rounded (B14).
 */
static void test_invalid_numbers(void) {
    const char* ids[] = {"1.5", "-1", "2147483647", "1e300", "1e999", "-1e999", "100000000000000000000000000000000000000000", "\"1\"", "null", "true"};
    char text[1024];

    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        snprintf(text, sizeof(text), "{\"SM\": {\"StateMachine\": {\"State\": {\"a\": {\"id\": %s, \"action\": \"loaderAction\"}}, \"Transition\": {}}}}", ids[i]);
        assert_refused(CS_ERR_INVALID_ID, "state a", text);

        snprintf(text, sizeof(text), "{\"SM\": {\"StateMachine\": {\"State\": {}, \"Transition\": {\"t\": {\"id\": %s}}}}}", ids[i]);
        assert_refused(CS_ERR_INVALID_ID, "transition t", text);

        snprintf(text, sizeof(text), "{\"SM\": {\"StateMachine\": {\"State\": {\"a\": {\"id\": 1, \"parent\": %s, \"action\": \"loaderAction\"}}, \"Transition\": {}}}}", ids[i]);
        assert_refused(CS_ERR_INVALID_PARENT, "(a)", text);
    }

    assert_refused(CS_ERR_INVALID_ID, "id_in", MACHINE(IDLE, "\"in\": {\"id\": 0, \"id_in\": \"-inf\", \"id_out\": 1, \"evaluation\": \"loaderEvaluation\"}"));
    assert_refused(CS_ERR_INVALID_ID, "id_out", MACHINE(IDLE, "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": -2147483647, \"evaluation\": \"loaderEvaluation\"}"));
}

/**
 * strict reaches the checks (D3).
 */
static void test_strict(void) {
    path = cs_support_write_file(MACHINE(IDLE, START));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, cs_load_json_file(sm, path, true));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_load_json_file(sm, path, false));
}

/**
 * A machine can be loaded after a refusal, but not on top of another one, which is left as it was.
 */
static void test_load_twice(void) {
    assert_refused(CS_ERR_INITIAL_TRANSITION, "initial", MACHINE(IDLE, END));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(MACHINE(IDLE, START ", " END)));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_EMPTY, cs_load_json_file(sm, path, false));
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(sm->states));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
}

/**
 * Functions that exist but not for the machine are missing, and the message tells what to do (B13): those of the C library, and
 * those written with the macro of the other kind.
 */
static void test_other_functions(void) {
    const char* transition = "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"exit\"}";
    char text[1024];

    snprintf(text, sizeof(text), MACHINE("\"idle\": {\"id\": 1, \"action\": \"pause\"}, \"next\": {\"id\": 2, \"action\": \"environ\"}", "%s"), transition);
    assert_refused(CS_ERR_MISSING_FUNCTION, "not found: pause (cs_action_pause), environ (cs_action_environ), exit (cs_evaluation_exit); ", text);
    assert_refused(CS_ERR_MISSING_FUNCTION, "CS_ACTION(name)", text);
    assert_refused(CS_ERR_MISSING_FUNCTION, "CS_EVALUATION(name)", text);
    assert_refused(CS_ERR_MISSING_FUNCTION, "-rdynamic", text);

    assert_refused(CS_ERR_MISSING_FUNCTION, "not found: loaderEvaluation (cs_action_loaderEvaluation), loaderAction (cs_evaluation_loaderAction); ",
                   MACHINE("\"idle\": {\"id\": 1, \"action\": \"loaderEvaluation\"}", "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"loaderAction\"}"));
}

/**
 * Each rule about the text of a file gives its own code. The shared cases check what is refused (File format).
 */
static void test_file_rules(void) {
    assert_refused(CS_ERR_INVALID_JSON, "UTF-8", MACHINE(IDLE, START) "\xFF");
    assert_refused(CS_ERR_INVALID_JSON, "UTF-8", MACHINE(IDLE, START) "\xE2\x98");
    assert_refused(CS_ERR_INVALID_JSON, "UTF-8", "{\"\xED\xA0\x80\": 1}");
    assert_refused(CS_ERR_INVALID_JSON, "UTF-8", "{\"\xF4\x90\x80\x80\": 1}");
    assert_refused(CS_ERR_INVALID_JSON, "NUL", "{\"\\\\\\u0000\": 1}");
    assert_refused(CS_ERR_INVALID_JSON, "NUL", "{\"\\\"\\u0000\": 1}");
    assert_refused(CS_ERR_INVALID_FORMAT, "\"a\" twice", "[[{\"a\": 1, \"b\": 2, \"a\": 3}]]");
    assert_refused(CS_ERR_INVALID_FORMAT, "\"go-home\" is not a function name", MACHINE("\"idle\": {\"id\": 1, \"action\": \"go-home\"}", START));
    assert_refused(CS_ERR_INVALID_FORMAT, "loaderAction is used both", MACHINE(IDLE, "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"loaderAction\"}"));
}

/**
 * The message tells the first problem of a text that is not strict JSON, with its line and its column in characters.
 */
static void test_strict_json(void) {
    const char* const texts[][2] = {
        {"\xEF\xBB\xBF{}", "line 1, column 1: a byte order mark"},
        {"{\n \"é\": \"é\t\"}", "line 2, column 9: a control character"},
        {"[1,\r\n 01]", "line 2, column 2: a number that starts with a useless 0"},
        {"[-00]", "column 2: a number that starts with a useless 0"},
        {"[+1]", "column 2: a number that starts with +"},
        {"[-+1]", "column 2: a number that starts with +"},
        {"[.5]", "column 2: a number without a digit before its point"},
        {"[1.]", "column 2: a number without a digit after its point"},
        {"[1.e3]", "column 2: a number without a digit after its point"},
        {"[1e+]", "column 2: a number without a digit after its e"},
        {"[-]", "column 2: - without a number"},
        {"[0x10]", "column 3: a comma or ] is expected"},
        {"[1.5.2]", "column 5: a comma or ] is expected"},
        {"[NaN]", "column 2: NaN or Infinity"},
        {"[Infinity]", "column 2: NaN or Infinity"},
        {"[-Infinity]", "column 2: NaN or Infinity"},
        {"[\"\\ud800\"]", "column 3: half of a surrogate pair"},
        {"[\"\\udc00\\ud800\"]", "column 3: half of a surrogate pair"},
        {"[\"\\ud800\\ud800\"]", "column 3: half of a surrogate pair"},
        {"[\"\\ud800\\n\"]", "column 3: half of a surrogate pair"},
        {"[\"\\u12g4\"]", "column 3: \\u without four hexadecimal digits"},
        {"[\"\\u12", "column 3: \\u without four hexadecimal digits"},
        {"[\"\\x41\"]", "column 3: a backslash that escapes nothing"},
        {"[\"\\", "column 3: a backslash that escapes nothing"},
        {"[\"a", "column 4: a text without its last quote"},
        {"{} }", "column 4: something after the end"},
        {"{}//", "column 3: something after the end"},
        {"[1 /* one */]", "column 4: a comma or ] is expected"},
        {"[// one\n1]", "column 2: a value is expected"},
        {"[1, ]", "column 3: a comma before a closing bracket"},
        {"{\"a\": 1,}", "column 8: a comma before a closing bracket"},
        {"[,1]", "column 2: a value is expected"},
        {"[1}", "column 3: a comma or ] is expected"},
        {"{\"a\": 1]", "column 8: a comma or } is expected"},
        {"{a: 1}", "column 2: a key between quotes is expected"},
        {"{\"a\" 1}", "column 6: a colon is expected"},
        {"{\"a\":}", "column 6: a value is expected"},
        {"[True]", "column 2: a value is expected"},
        {"[truefalse]", "column 6: a comma or ] is expected"},
        {"[1]\f", "column 4: something after the end"},
        {" \n", "line 2, column 1: a value is expected"},
    };

    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
        assert_refused(CS_ERR_INVALID_JSON, texts[i][1], texts[i][0]);
    }
}

/**
 * What strict JSON accepts is read: the refusal comes later, as none of these texts is a machine.
 */
static void test_valid_json(void) {
    const char* const texts[] = {"0",
                                 "-0",
                                 " [ ] ",
                                 "{ }",
                                 "\"\"",
                                 "[0.5, -0.50, 1e3, 1E+3, 1e-03, 10, 0e0]",
                                 "\t\r\n[true, false, null]\n\r\t ",
                                 "[\"\\\"\\\\\\/\\b\\f\\n\\r\\t\\u001f\\u00E9\"]",
                                 "[\"\\ud83e\\udd16\\uDBFF\\uDFFF\"]",
                                 "[\"\x7F // , ] \xEF\xBB\xBF\"]",
                                 "{\"a\": [{}, []], \"\": {\"a\": [[]]}}"};

    for (size_t i = 0; i < sizeof(texts) / sizeof(texts[0]); i++) {
        assert_refused(CS_ERR_INVALID_FORMAT, "SM.StateMachine", texts[i]);
    }
}

/**
 * Lists and objects are read to 64 levels. A file nested much deeper costs neither memory nor stack.
 */
static void test_nesting(void) {
    const size_t large = 1000000;
    char text[256] = "";

    for (size_t depth = 64; depth <= 65; depth++) {
        memset(text, '[', depth);
        memset(text + depth, ']', depth);
        text[2 * depth] = '\0';
        assert_refused(depth == 64 ? CS_ERR_INVALID_FORMAT : CS_ERR_INVALID_JSON, depth == 64 ? "SM.StateMachine" : "column 65: more than 64 levels", text);
    }

    char* deep = (char*)malloc(large + 1);
    TEST_ASSERT_NOT_NULL(deep);
    memset(deep, '[', large);
    deep[large] = '\0';
    cs_err_t error = load(deep);
    free(deep);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_JSON, error);
}

/**
 * A machine emptied by hand can load another file, and nothing is lost: the sanitizer of a Debug build would tell it.
 */
static void test_load_after_removing(void) {
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(MACHINE(IDLE, START)));
        cs_remove_state(sm, 1);
        cs_remove_transition(sm, 0);
    }
}

/**
 * 1.0 is read in the same way whatever the language that the program chose for its numbers.
 */
static void test_decimal_point(void) {
    if (setlocale(LC_NUMERIC, "de_DE.utf8") == NULL && setlocale(LC_NUMERIC, "fr_FR.utf8") == NULL) {
        TEST_IGNORE_MESSAGE("no language with a decimal comma is installed");
    }

    cs_err_t error = load(MACHINE("\"idle\": {\"id\": 1.0, \"action\": \"loaderAction\"}", START));
    setlocale(LC_NUMERIC, "C");
    TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_OK, error, cs_get_error(sm)->message);
}

/**
 * A file that is larger than the first block read is read whole.
 */
static void test_large_file(void) {
    static char text[20000];

    for (int size = 4090; size < 4100; size++) {
        snprintf(text, sizeof(text), "%s%*s", MACHINE(IDLE, START), size, "");
        text[size] = '\0';
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(text));
        cs_remove_state(sm, 1);
        cs_remove_transition(sm, 0);
    }

    snprintf(text, sizeof(text), "%*s%s", 18000, "", MACHINE(IDLE, START));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, load(text));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_load);
    RUN_TEST(test_file_order);
    RUN_TEST(test_missing_functions);
    RUN_TEST(test_nothing_written);
    RUN_TEST(test_unreadable_file);
    RUN_TEST(test_invalid_json);
    RUN_TEST(test_invalid_format);
    RUN_TEST(test_invalid_numbers);
    RUN_TEST(test_strict);
    RUN_TEST(test_load_twice);
    RUN_TEST(test_other_functions);
    RUN_TEST(test_file_rules);
    RUN_TEST(test_strict_json);
    RUN_TEST(test_valid_json);
    RUN_TEST(test_nesting);
    RUN_TEST(test_load_after_removing);
    RUN_TEST(test_decimal_point);
    RUN_TEST(test_large_file);

    return UNITY_END();
}
