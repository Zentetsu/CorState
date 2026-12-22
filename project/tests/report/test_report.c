/*
 * File: test_report.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#include <string.h>

#include "report/report.h"
#include "support/support.h"
#include "unity.h"

static StateMachine* sm = NULL;
static CsEvent lastEvent;
static int eventCount = 0;

/**
 * Create a machine before each test.
 */
void setUp(void) { sm = csCreateStateMachine("report"); }

/**
 * Free the machine after each test.
 */
void tearDown(void) { csFreeStateMachine(&sm); }

/**
 * Keep the event received, and count it in the user data.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData The address of the counter.
 */
static void keepEvent(const StateMachine* machine, const CsEvent* event, void* userData) {
    TEST_ASSERT_EQUAL_PTR(sm, machine);
    lastEvent = *event;
    (*(int*)userData)++;
}

/**
 * An error keeps its code, its state and its text, and is given back.
 */
static void testSetError(void) {
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ID, setError(sm, CS_ERR_INVALID_ID, 7, "state %d is %s", 7, "wrong"));

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ID, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(7, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("state 7 is wrong", csGetError(sm)->m_message);
}

/**
 * A long message is not cut, and a short one can follow it.
 */
static void testLongMessage(void) {
    char text[5001];

    memset(text, 'x', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';

    setError(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "%s", text);
    TEST_ASSERT_EQUAL_STRING(text, csGetError(sm)->m_message);

    setError(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "%s", "short");
    TEST_ASSERT_EQUAL_STRING("short", csGetError(sm)->m_message);
}

/**
 * After clearError, nothing is left of the error.
 */
static void testClearError(void) {
    setError(sm, CS_ERR_INVALID_ID, 7, "wrong");
    clearError(sm);

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("", csGetError(sm)->m_message);
}

/**
 * The error of a blocked state gives its ID and its name, in the memory reserved (D1, B18).
 */
static void testBlockedError(void) {
    State* idle = addState(sm, 1, CS_NO_ID, false, NULL);
    State* work = addState(sm, 2147483646, CS_NO_ID, false, NULL);

    csSetStName(idle, "a_name_that_is_longer_than_the_other");
    TEST_ASSERT_TRUE(reserveMessage(sm));
    const char* message = sm->m_message;
    size_t size = sm->m_messageSize;

    setBlockedError(sm, idle);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(1, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "a_name_that_is_longer_than_the_other"));

    setBlockedError(sm, work);
    TEST_ASSERT_EQUAL_INT(2147483646, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "unnamed"));

    TEST_ASSERT_EQUAL_PTR(message, sm->m_message);
    TEST_ASSERT_EQUAL_size_t(size, sm->m_messageSize);
}

/**
 * The error of a false initial transition names no state (D1).
 */
static void testBlockedBeforeFirstState(void) {
    setBlockedError(sm, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "initial transition"));
}

/**
 * An event reaches the handler with the user data, and nothing happens without handler (B17).
 */
static void testReportEvent(void) {
    eventCount = 0;
    reportEvent(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    csSetReportHandler(sm, keepEvent, &eventCount);
    reportEvent(sm, CS_EVENT_TRANSITION, 3, 4);
    TEST_ASSERT_EQUAL_INT(1, eventCount);
    TEST_ASSERT_EQUAL_INT(CS_EVENT_TRANSITION, lastEvent.m_type);
    TEST_ASSERT_EQUAL_INT(3, lastEvent.m_transitionId);
    TEST_ASSERT_EQUAL_INT(4, lastEvent.m_stateId);

    csSetReportHandler(sm, NULL, NULL);
    reportEvent(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);
    TEST_ASSERT_EQUAL_INT(1, eventCount);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testSetError);
    RUN_TEST(testLongMessage);
    RUN_TEST(testClearError);
    RUN_TEST(testBlockedError);
    RUN_TEST(testBlockedBeforeFirstState);
    RUN_TEST(testReportEvent);

    return UNITY_END();
}
