/*
 * File: test_state.c
 * Created Date: Tuesday, December 22nd 2026, 3:38:23 pm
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
static void inner_action(void) { calls++; }

/**
 * A new state has its ID and nothing else.
 */
static void test_create_state_instance(void) {
    cs_state_t* st = cs_create_state(7);

    TEST_ASSERT_NOT_NULL(st);
    TEST_ASSERT_EQUAL_INT(7, cs_get_st_id(st));
    TEST_ASSERT_EQUAL_INT(0, cs_get_st_encapsulated_module(st));
    TEST_ASSERT_NULL(st->action);
    TEST_ASSERT_NULL(st->name);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, st->parent_id);

    cs_free_state(&st);

    TEST_ASSERT_NULL(st);
}

/**
 * Each setter reaches its field.
 */
static void test_set_state(void) {
    cs_state_t* st = cs_create_state(1);

    cs_set_st_name(st, "work");
    cs_set_st_action(st, inner_action);
    cs_set_st_encapsulated_module(st, 1);
    cs_set_st_parent(st, 3);

    TEST_ASSERT_EQUAL_STRING("work", st->name);
    TEST_ASSERT_NOT_NULL(st->action);
    TEST_ASSERT_EQUAL_INT(1, cs_get_st_encapsulated_module(st));
    TEST_ASSERT_EQUAL_INT(3, st->parent_id);

    cs_free_state(&st);
}

/**
 * The action is called once, and its absence is not an error.
 */
static void test_run_action(void) {
    cs_state_t* st = cs_create_state(1);

    cs_state_run_action(st);
    TEST_ASSERT_EQUAL_INT(0, calls);

    cs_set_st_action(st, inner_action);
    cs_state_run_action(st);
    TEST_ASSERT_EQUAL_INT(1, calls);

    cs_free_state(&st);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_state_instance);
    RUN_TEST(test_set_state);
    RUN_TEST(test_run_action);

    return UNITY_END();
}
