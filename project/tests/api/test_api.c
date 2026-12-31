/*
 * File: test_api.c
 * Created Date: Sunday, December 22nd 2024, 2:11:57 pm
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
 * Copyright (c) 2024 Zentetsu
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

#include "corstate/corstate.h"
#include "support/support.h"
#include "unity.h"

/**
 * Forget the calls before each test.
 */
void setUp(void) { cs_support_clear_log(); }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Action of the states of the machines built by hand.
 */
static void inner_action(void) { cs_support_add_to_log("action"); }

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int inner_evaluation(void) { return 1; }

/**
 * Write in the user data the number of the state entered.
 * @param sm The machine that reports.
 * @param event The event.
 * @param user_data The text to complete.
 */
static void keep_states(const cs_state_machine_t* sm, const cs_event_t* event, void* user_data) {
    char* text = (char*)user_data;

    if (event->type == CS_EVENT_STATE_ENTERED) {
        size_t length = strlen(text);
        snprintf(text + length, 64 - length, "%d", event->state_id);
    }
}

/**
 * A machine built by hand runs from its initial transition to its final one.
 */
static void test_run_simple_sm(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");
    cs_state_t* st = cs_create_state(0);
    cs_transition_t* tr1 = cs_create_transition(0);
    cs_transition_t* tr2 = cs_create_transition(1);

    cs_set_st_action(st, inner_action);
    cs_set_tr_in_out_id(tr1, CS_INITIAL, cs_get_st_id(st));
    cs_set_evaluation(tr1, inner_evaluation);
    cs_set_tr_in_out_id(tr2, cs_get_st_id(st), CS_FINAL);
    cs_set_evaluation(tr2, inner_evaluation);

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_state(sm, st));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_transition(sm, tr1));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_transition(sm, tr2));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("action", cs_support_get_log());

    cs_free_state_machine(&sm);
}

/**
 * The machine of test_1.json is loaded, finds its functions in this program, and runs to its end.
 */
static void test_load_json_file(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");
    char states[64] = "";

    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/test_1.json", true), cs_get_error(sm)->message);
    cs_set_report_handler(sm, keep_states, states);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("01", states);

    cs_free_state_machine(&sm);
}

/**
 * The machine of test_2.json is loaded, and gets blocked in the inner state s3 (D1, D2): its transition t7 is not an
 * interrupt, so it waits for the end of the inner machine.
 */
static void test_load_json_file2(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");
    char states[64] = "";

    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/test_2.json", false), cs_get_error(sm)->message);
    cs_set_report_handler(sm, keep_states, states);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(3, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "s3"));
    TEST_ASSERT_EQUAL_STRING("0123", states);

    cs_free_state_machine(&sm);
}

/**
 * Two machines loaded from the same or another file, and stepped in turn, run as if each was alone (B19). One ends, the
 * other gets blocked, and a stop reaches the third only.
 */
static void test_several_machines(void) {
    cs_state_machine_t* sm1 = cs_create_state_machine("SM1");
    cs_state_machine_t* sm2 = cs_create_state_machine("SM2");
    cs_state_machine_t* sm3 = cs_create_state_machine("SM3");
    char states[3][64] = {"", "", ""};

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_load_json_file(sm1, CS_TEST_DATA_DIR "/test_1.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_load_json_file(sm2, CS_TEST_DATA_DIR "/test_2.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_load_json_file(sm3, CS_TEST_DATA_DIR "/test_1.json", false));
    cs_set_report_handler(sm1, keep_states, states[0]);
    cs_set_report_handler(sm2, keep_states, states[1]);
    cs_set_report_handler(sm3, keep_states, states[2]);

    for (int i = 0; i < 10; i++) {
        cs_step(sm1);
        cs_step(sm2);
        cs_step(sm3);
        cs_stop(sm3);
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm1));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm2));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm3));
    TEST_ASSERT_EQUAL_STRING("01", states[0]);
    TEST_ASSERT_EQUAL_STRING("0123", states[1]);
    TEST_ASSERT_EQUAL_STRING("0", states[2]);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm1)->code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, cs_get_error(sm2)->code);

    cs_free_state_machine(&sm2);
    cs_restart(sm1);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm1));
    cs_free_state_machine(&sm1);
    cs_free_state_machine(&sm3);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_run_simple_sm);
    RUN_TEST(test_load_json_file);
    RUN_TEST(test_load_json_file2);
    RUN_TEST(test_several_machines);

    return UNITY_END();
}
