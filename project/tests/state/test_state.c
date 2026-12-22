/*
 * File: test_state.c
 * Created Date: Tuesday, December 22nd 2026, 3:38:23 pm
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

#include "machine/state.h"
#include "unity.h"

static int calls = 0;

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Count the calls of the action.
 */
static void innerAction(void) { calls++; }

/**
 * A new state has its ID and nothing else.
 */
static void testCreateStateInstance(void) {
    State* st = csCreateState(7);

    TEST_ASSERT_NOT_NULL(st);
    TEST_ASSERT_EQUAL_INT(7, csGetStID(st));
    TEST_ASSERT_EQUAL_INT(0, csGetStEncapsulatedModule(st));
    TEST_ASSERT_NULL(st->m_action);
    TEST_ASSERT_NULL(st->m_name);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, st->m_parentId);

    csFreeState(&st);

    TEST_ASSERT_NULL(st);
}

/**
 * Each setter reaches its field.
 */
static void testSetState(void) {
    State* st = csCreateState(1);

    csSetStName(st, "work");
    csSetStAction(st, innerAction);
    csSetStEncapsulatedModule(st, 1);
    csSetStParent(st, 3);

    TEST_ASSERT_EQUAL_STRING("work", st->m_name);
    TEST_ASSERT_NOT_NULL(st->m_action);
    TEST_ASSERT_EQUAL_INT(1, csGetStEncapsulatedModule(st));
    TEST_ASSERT_EQUAL_INT(3, st->m_parentId);

    csFreeState(&st);
}

/**
 * The action is called once, and its absence is not an error.
 */
static void testRunAction(void) {
    State* st = csCreateState(1);

    runAction(st);
    TEST_ASSERT_EQUAL_INT(0, calls);

    csSetStAction(st, innerAction);
    runAction(st);
    TEST_ASSERT_EQUAL_INT(1, calls);

    csFreeState(&st);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreateStateInstance);
    RUN_TEST(testSetState);
    RUN_TEST(testRunAction);

    return UNITY_END();
}
