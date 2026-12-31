/*
 * File: test_parents.c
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

#include <pthread.h>
#include <string.h>

#include "integrity/parents.h"
#include "support/support.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;

/**
 * Create a machine before each test.
 */
void setUp(void) { sm = cs_create_state_machine("parents"); }

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * Build a machine of three levels without parents: 1 -> 2 { 3 { 4 -> 5 } }, and the state 6 that nothing reaches.
 */
static void build_three_levels(void) {
    for (int id = 1; id <= 6; id++) {
        cs_support_add_state(sm, id, CS_NO_ID, id == 2 || id == 3, NULL);
    }

    cs_support_add_transition(sm, 0, CS_INITIAL, 1, NULL);
    cs_support_add_transition(sm, 1, 1, 2, NULL);
    cs_support_add_transition(sm, 2, -2, 3, NULL);
    cs_support_add_transition(sm, 3, -3, 4, NULL);
    cs_support_add_transition(sm, 4, 4, 5, NULL);
    cs_support_add_transition(sm, 5, 5, -3, NULL);
    cs_support_add_transition(sm, 6, 3, -2, NULL);
    cs_support_add_transition(sm, 7, 2, CS_FINAL, NULL);
}

/**
 * The container of each state is found at any depth, and a state never reached is at the top level.
 */
static void test_infer_parents(void) {
    const int parents[] = {CS_NO_ID, CS_NO_ID, 2, 3, 3, CS_NO_ID};

    build_three_levels();
    TEST_ASSERT_FALSE(cs_parents_has_parents(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_parents_infer(sm));
    TEST_ASSERT_TRUE(cs_parents_has_parents(sm));

    for (int id = 1; id <= 6; id++) {
        TEST_ASSERT_EQUAL_INT(parents[id - 1], cs_state_machine_find_state(sm, id)->parent_id);
    }
}

/**
 * A state reached at two levels is refused, and the message asks for parent keys.
 */
static void test_ambiguous_parent(void) {
    build_three_levels();
    cs_support_add_transition(sm, 8, 1, 4, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_AMBIGUOUS_PARENT, cs_parents_infer(sm));
    TEST_ASSERT_EQUAL_INT(4, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "add `parent` keys"));
}

/**
 * Inferred parents are forgotten before a new check, given ones are not.
 */
static void test_forget_inferred_parents(void) {
    build_three_levels();
    cs_parents_infer(sm);
    TEST_ASSERT_TRUE(strlen(cs_parents_get_parent_advice(sm)) > 0);

    cs_parents_forget_inferred(sm);
    TEST_ASSERT_FALSE(cs_parents_has_parents(sm));
    TEST_ASSERT_EQUAL_STRING("", cs_parents_get_parent_advice(sm));

    cs_set_st_parent(cs_state_machine_find_state(sm, 3), 2);
    cs_parents_forget_inferred(sm);
    TEST_ASSERT_EQUAL_INT(2, cs_state_machine_find_state(sm, 3)->parent_id);
}

/**
 * A state is inside all its containers, but not inside itself nor its neighbours.
 */
static void test_is_inside(void) {
    build_three_levels();
    cs_parents_infer(sm);

    TEST_ASSERT_TRUE(cs_parents_is_inside(sm, 4, 3));
    TEST_ASSERT_TRUE(cs_parents_is_inside(sm, 4, 2));
    TEST_ASSERT_FALSE(cs_parents_is_inside(sm, 4, 4));
    TEST_ASSERT_FALSE(cs_parents_is_inside(sm, 4, 5));
    TEST_ASSERT_FALSE(cs_parents_is_inside(sm, 2, 3));
    TEST_ASSERT_FALSE(cs_parents_is_inside(sm, 1, 2));
}

/**
 * The depth is the number of containers.
 */
static void test_get_depth(void) {
    build_three_levels();
    cs_parents_infer(sm);

    TEST_ASSERT_EQUAL_INT(0, cs_parents_get_depth(sm, 2));
    TEST_ASSERT_EQUAL_INT(1, cs_parents_get_depth(sm, 3));
    TEST_ASSERT_EQUAL_INT(2, cs_parents_get_depth(sm, 5));
}

/**
 * Check a machine.
 * @param argument Receives the error code.
 * @return NULL.
 */
static void* check_in_thread(void* argument) {
    *(cs_err_t*)argument = cs_parents_infer(sm);

    return NULL;
}

/**
 * The parents of a long chain of states are worked out on a small stack: its length does not depend on the file.
 */
static void test_long_chain(void) {
    pthread_attr_t attributes;
    pthread_t thread;
    cs_err_t error = CS_ERR_BLOCKED;

    for (int id = 1; id <= 3000; id++) {
        cs_support_add_state(sm, id, CS_NO_ID, false, NULL);
        cs_support_add_transition(sm, id, id == 1 ? CS_INITIAL : id - 1, id, NULL);
    }

    pthread_attr_init(&attributes);
    TEST_ASSERT_EQUAL_INT(0, pthread_attr_setstacksize(&attributes, 128 * 1024));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, &attributes, check_in_thread, &error));
    pthread_join(thread, NULL);
    pthread_attr_destroy(&attributes);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, error);
    TEST_ASSERT_TRUE(cs_state_machine_find_state(sm, 3000)->parent_inferred);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_infer_parents);
    RUN_TEST(test_ambiguous_parent);
    RUN_TEST(test_forget_inferred_parents);
    RUN_TEST(test_is_inside);
    RUN_TEST(test_get_depth);
    RUN_TEST(test_long_chain);

    return UNITY_END();
}
