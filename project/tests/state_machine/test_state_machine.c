/*
 * File: test_state_machine.c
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

#include "machine/state_machine.h"
#include "unity.h"

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * A new machine is empty and has no error.
 */
static void test_create_state_machine_instance(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");

    TEST_ASSERT_NOT_NULL(sm);
    TEST_ASSERT_EQUAL_STRING("SM1", cs_get_name(sm));
    TEST_ASSERT_NOT_NULL(sm->states);
    TEST_ASSERT_NOT_NULL(sm->transitions);
    TEST_ASSERT_NOT_NULL(sm->states_stack);
    TEST_ASSERT_NOT_NULL(sm->spare_stack);
    TEST_ASSERT_NULL(sm->data);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_STRING("", cs_get_error(sm)->message);

    cs_free_state_machine(&sm);

    TEST_ASSERT_NULL(sm);
}

/**
 * A state added is found by its ID.
 */
static void test_add_state_to_sm(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");
    cs_state_t* st = cs_create_state(4);
    int key = 4;

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_state(sm, st));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_state(sm, NULL));
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(sm->states));
    TEST_ASSERT_EQUAL_PTR(st, cs_dictionary_get_by_key(sm->states, &key));

    cs_free_state_machine(&sm);
}

/**
 * A transition added is found by its ID.
 */
static void test_add_transition_to_sm(void) {
    cs_state_machine_t* sm = cs_create_state_machine("SM1");
    cs_transition_t* tr = cs_create_transition(4);
    int key = 4;

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_transition(sm, tr));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_transition(sm, NULL));
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(sm->transitions));
    TEST_ASSERT_EQUAL_PTR(tr, cs_dictionary_get_by_key(sm->transitions, &key));

    cs_free_state_machine(&sm);
}

/**
 * Two machines can use the same IDs (B19).
 */
static void test_two_machines(void) {
    cs_state_machine_t* sm1 = cs_create_state_machine("SM1");
    cs_state_machine_t* sm2 = cs_create_state_machine("SM2");
    cs_state_t* st1 = cs_create_state(1);
    cs_state_t* st2 = cs_create_state(1);
    int key = 1;

    cs_add_state(sm1, st1);
    cs_add_state(sm2, st2);

    TEST_ASSERT_EQUAL_PTR(st1, cs_dictionary_get_by_key(sm1->states, &key));
    TEST_ASSERT_EQUAL_PTR(st2, cs_dictionary_get_by_key(sm2->states, &key));

    cs_free_state_machine(&sm1);
    cs_free_state_machine(&sm2);
}

/**
 * A state or a transition belongs to one machine, once: adding it again, to this machine or to another one, is refused, and it
 * can only be freed by removing it.
 */
static void test_one_owner(void) {
    cs_state_machine_t* sm1 = cs_create_state_machine("SM1");
    cs_state_machine_t* sm2 = cs_create_state_machine("SM2");
    cs_state_t* state = cs_create_state(1);
    cs_transition_t* transition = cs_create_transition(1);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_add_state(sm1, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_add_transition(sm1, transition));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, cs_add_state(sm1, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, cs_add_state(sm2, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, cs_add_transition(sm1, transition));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, cs_add_transition(sm2, transition));
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(sm1->states));
    TEST_ASSERT_EQUAL_INT(1, cs_dictionary_get_size(sm1->transitions));

    cs_free_state(&state);
    cs_free_transition(&transition);
    TEST_ASSERT_EQUAL_PTR(state, cs_state_machine_find_state(sm1, 1));
    TEST_ASSERT_EQUAL_INT(1, cs_get_tr_id(transition));

    cs_remove_state(sm1, 1);
    cs_remove_transition(sm1, 1);
    TEST_ASSERT_EQUAL_INT(0, cs_dictionary_get_size(sm1->states));
    cs_free_state_machine(&sm1);
    cs_free_state_machine(&sm2);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_state_machine_instance);
    RUN_TEST(test_add_state_to_sm);
    RUN_TEST(test_add_transition_to_sm);
    RUN_TEST(test_two_machines);
    RUN_TEST(test_one_owner);

    return UNITY_END();
}
