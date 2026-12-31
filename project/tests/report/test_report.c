/*
 * File: test_report.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#include <string.h>

#include "report/report.h"
#include "support/support.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;
static cs_event_t last_event;
static int event_count = 0;

/**
 * Create a machine before each test.
 */
void setUp(void) { sm = cs_create_state_machine("report"); }

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * Keep the event received, and count it in the user data.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data The address of the counter.
 */
static void keep_event(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    TEST_ASSERT_EQUAL_PTR(sm, machine);
    last_event = *event;
    (*(int*)user_data)++;
}

/**
 * An error keeps its code, its state and its text, and is given back.
 */
static void test_set_error(void) {
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ID, cs_report_set_error(sm, CS_ERR_INVALID_ID, 7, "state %d is %s", 7, "wrong"));

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ID, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(7, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_STRING("state 7 is wrong", cs_get_error(sm)->message);
}

/**
 * A long message is not cut, and a short one can follow it.
 */
static void test_long_message(void) {
    char text[5001];

    memset(text, 'x', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';

    cs_report_set_error(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "%s", text);
    TEST_ASSERT_EQUAL_STRING(text, cs_get_error(sm)->message);

    cs_report_set_error(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "%s", "short");
    TEST_ASSERT_EQUAL_STRING("short", cs_get_error(sm)->message);
}

/**
 * After cs_report_clear_error, nothing is left of the error.
 */
static void test_clear_error(void) {
    cs_report_set_error(sm, CS_ERR_INVALID_ID, 7, "wrong");
    cs_report_clear_error(sm);

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_STRING("", cs_get_error(sm)->message);
}

/**
 * The error of a blocked state gives its ID and its name, in the memory reserved (D1, B18).
 */
static void test_blocked_error(void) {
    cs_state_t* idle = cs_support_add_state(sm, 1, CS_NO_ID, false, NULL);
    cs_state_t* work = cs_support_add_state(sm, 2147483646, CS_NO_ID, false, NULL);

    cs_set_st_name(idle, "a_name_that_is_longer_than_the_other");
    TEST_ASSERT_TRUE(cs_report_reserve_message(sm));
    const char* message = sm->message;
    size_t size = sm->message_size;

    cs_report_set_blocked_error(sm, idle);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(1, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "a_name_that_is_longer_than_the_other"));

    cs_report_set_blocked_error(sm, work);
    TEST_ASSERT_EQUAL_INT(2147483646, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "unnamed"));

    TEST_ASSERT_EQUAL_PTR(message, sm->message);
    TEST_ASSERT_EQUAL_size_t(size, sm->message_size);
}

/**
 * The error of a false initial transition names no state (D1).
 */
static void test_blocked_before_first_state(void) {
    cs_report_set_blocked_error(sm, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "initial transition"));
}

/**
 * An event reaches the handler with the user data, and nothing happens without handler (B17).
 */
static void test_report_event(void) {
    event_count = 0;
    cs_report_event(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    cs_set_report_handler(sm, keep_event, &event_count);
    cs_report_event(sm, CS_EVENT_TRANSITION, 3, 4);
    TEST_ASSERT_EQUAL_INT(1, event_count);
    TEST_ASSERT_EQUAL_INT(CS_EVENT_TRANSITION, last_event.type);
    TEST_ASSERT_EQUAL_INT(3, last_event.transition_id);
    TEST_ASSERT_EQUAL_INT(4, last_event.state_id);

    cs_set_report_handler(sm, NULL, NULL);
    cs_report_event(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);
    TEST_ASSERT_EQUAL_INT(1, event_count);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_set_error);
    RUN_TEST(test_long_message);
    RUN_TEST(test_clear_error);
    RUN_TEST(test_blocked_error);
    RUN_TEST(test_blocked_before_first_state);
    RUN_TEST(test_report_event);

    return UNITY_END();
}
