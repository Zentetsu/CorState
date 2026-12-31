/*
 * File: test_integrity.c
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

#include "integrity/integrity.h"
#include "support/support.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;

/**
 * Do nothing.
 */
static void rest(void) {}

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * Build a right machine before each test: 1 -> 2 { 3 } -> end, with the parents given.
 */
void setUp(void) {
    sm = cs_create_state_machine("integrity");
    cs_support_add_state(sm, 1, CS_NO_ID, false, rest);
    cs_support_add_state(sm, 2, CS_NO_ID, true, rest);
    cs_support_add_state(sm, 3, 2, false, rest);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, 2, always);
    cs_support_add_transition(sm, 2, -2, 3, always);
    cs_support_add_transition(sm, 3, 3, -2, always);
    cs_support_add_transition(sm, 4, 2, CS_FINAL, always);
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * Check that the machine is refused, with a message, and that it cannot run.
 * @param error The error code expected.
 */
static void assert_refused(cs_err_t error) {
    TEST_ASSERT_EQUAL_HEX(error, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(error, cs_get_error(sm)->code);
    TEST_ASSERT_TRUE(strlen(cs_get_error(sm)->message) > 0);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, cs_get_error(sm)->code);
}

/**
 * Get a transition of the machine.
 * @param id The ID of the transition.
 * @return The transition.
 */
static cs_transition_t* get_transition(int id) { return (cs_transition_t*)cs_dictionary_get_by_key(sm->transitions, &id); }

/**
 * A right machine is accepted, with strict too, and is ready.
 */
static void test_right_machine(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_TRUE(sm->ready);
    TEST_ASSERT_EQUAL_INT(2, cs_generic_list_get_size(sm->spare_stack));
}

/**
 * An empty machine has no initial transition.
 */
static void test_empty_machine(void) {
    cs_state_machine_empty(sm);
    assert_refused(CS_ERR_INITIAL_TRANSITION);
}

/**
 * Any change asks for a new check.
 */
static void test_change_needs_check(void) {
    cs_check_state_machine_integrity(sm, false);
    cs_support_add_state(sm, 4, CS_NO_ID, false, rest);
    TEST_ASSERT_FALSE(sm->ready);

    cs_check_state_machine_integrity(sm, false);
    cs_remove_state(sm, 4);
    TEST_ASSERT_FALSE(sm->ready);

    cs_check_state_machine_integrity(sm, false);
    cs_support_add_transition(sm, 5, 1, CS_FINAL, always);
    TEST_ASSERT_FALSE(sm->ready);

    cs_check_state_machine_integrity(sm, false);
    cs_remove_transition(sm, 5);
    TEST_ASSERT_FALSE(sm->ready);
}

/**
 * An ID outside 0 to CS_MAX_ID is refused, for a state and for a transition.
 */
static void test_invalid_ids(void) {
    cs_support_add_state(sm, -5, CS_NO_ID, false, rest);
    assert_refused(CS_ERR_INVALID_ID);
    cs_remove_state(sm, -5);

    cs_support_add_transition(sm, 2147483647, 1, CS_FINAL, always);
    assert_refused(CS_ERR_INVALID_ID);
}

/**
 * Two states or two transitions with the same ID are refused.
 */
static void test_duplicate_ids(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, rest);
    assert_refused(CS_ERR_DUPLICATE_STATE);
    cs_remove_state(sm, 1);

    cs_support_add_transition(sm, 1, 1, CS_FINAL, always);
    assert_refused(CS_ERR_DUPLICATE_TRANSITION);
}

/**
 * IDs that share their first byte are not duplicates.
 */
static void test_ids_with_same_first_byte(void) {
    cs_support_add_state(sm, 0, CS_NO_ID, false, rest);
    cs_support_add_state(sm, 256, CS_NO_ID, false, rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
}

/**
 * A transition from or to a state that does not exist is refused, also with the smallest integer as an end.
 */
static void test_unknown_states(void) {
    cs_set_tr_in_out_id(get_transition(1), 9, 2);
    assert_refused(CS_ERR_UNKNOWN_STATE);
    cs_set_tr_in_out_id(get_transition(1), 1, -9);
    assert_refused(CS_ERR_UNKNOWN_STATE);
    cs_set_tr_in_out_id(get_transition(1), INT_MIN, 2);
    assert_refused(CS_ERR_UNKNOWN_STATE);
    cs_set_tr_in_out_id(get_transition(1), 1, CS_INITIAL);
    assert_refused(CS_ERR_UNKNOWN_STATE);
}

/**
 * There must be exactly one initial transition, to a state.
 */
static void test_initial_transition(void) {
    cs_support_add_transition(sm, 5, CS_INITIAL, 1, always);
    assert_refused(CS_ERR_INITIAL_TRANSITION);

    cs_set_tr_in_out_id(get_transition(5), 1, CS_FINAL);
    cs_set_tr_in_out_id(get_transition(0), CS_INITIAL, -2);
    assert_refused(CS_ERR_INITIAL_TRANSITION);
}

/**
 * Any number of final transitions is accepted, and exactly one with strict (D3).
 */
static void test_final_transitions(void) {
    cs_support_add_transition(sm, 5, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, cs_check_state_machine_integrity(sm, true));

    cs_remove_transition(sm, 4);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));

    cs_remove_transition(sm, 5);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, cs_check_state_machine_integrity(sm, true));
}

/**
 * An encapsulating state cannot have the ID 0.
 */
static void test_encapsulation_zero(void) {
    cs_support_add_state(sm, 0, CS_NO_ID, true, rest);
    assert_refused(CS_ERR_ENCAPSULATION_ZERO);
}

/**
 * An interrupt starts at an encapsulating state: not at a plain one, nor at an entry, nor at the beginning.
 */
static void test_interrupts(void) {
    cs_set_tr_interrupt(get_transition(4), true);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));

    for (int id = 0; id <= 2; id++) {
        cs_set_tr_interrupt(get_transition(id), true);
        assert_refused(CS_ERR_INVALID_INTERRUPT);
        cs_set_tr_interrupt(get_transition(id), false);
    }
}

/**
 * Every state without action and every transition without evaluation is listed (B13).
 */
static void test_missing_functions(void) {
    cs_set_st_action(cs_state_machine_find_state(sm, 1), NULL);
    cs_set_st_name(cs_state_machine_find_state(sm, 1), "idle");
    cs_set_st_action(cs_state_machine_find_state(sm, 3), NULL);
    cs_set_evaluation(get_transition(4), NULL);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "state 1 (idle), state 3 (unnamed), transition 4"));
}

/**
 * The parents given exist, and are exactly the encapsulating states.
 */
static void test_parents(void) {
    cs_set_st_parent(cs_state_machine_find_state(sm, 1), 9);
    assert_refused(CS_ERR_INVALID_PARENT);

    cs_set_st_parent(cs_state_machine_find_state(sm, 1), 3);
    assert_refused(CS_ERR_INVALID_PARENT);

    cs_set_st_parent(cs_state_machine_find_state(sm, 1), CS_NO_ID);
    cs_set_st_encapsulated_module(cs_state_machine_find_state(sm, 1), 1);
    assert_refused(CS_ERR_INVALID_PARENT);
    TEST_ASSERT_NULL(strstr(cs_get_error(sm)->message, "add `parent` keys"));
}

/**
 * States that contain each other, or themselves, are refused.
 */
static void test_parent_loop(void) {
    cs_set_st_parent(cs_state_machine_find_state(sm, 2), 2);
    assert_refused(CS_ERR_PARENT_LOOP);

    cs_set_st_parent(cs_state_machine_find_state(sm, 2), 3);
    cs_set_st_encapsulated_module(cs_state_machine_find_state(sm, 3), 1);
    assert_refused(CS_ERR_PARENT_LOOP);
}

/**
 * Without any parent given, they are inferred, and inferred again after a change.
 */
static void test_inferred_parents(void) {
    cs_set_st_parent(cs_state_machine_find_state(sm, 3), CS_NO_ID);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_INT(2, cs_state_machine_find_state(sm, 3)->parent_id);

    cs_support_add_state(sm, 4, CS_NO_ID, false, rest);
    cs_set_tr_in_out_id(get_transition(3), 3, 4);
    cs_support_add_transition(sm, 5, 4, -2, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_INT(2, cs_state_machine_find_state(sm, 4)->parent_id);
}

/**
 * Without any parent given, an encapsulating state needs an entry, and the message suggests parent keys.
 */
static void test_inferred_without_entry(void) {
    cs_set_st_parent(cs_state_machine_find_state(sm, 3), CS_NO_ID);
    cs_remove_transition(sm, 2);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_PARENT, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "add `parent` keys"));
}

/**
 * The opposite of an ID is used with an encapsulating state only.
 */
static void test_not_encapsulating(void) {
    cs_set_tr_in_out_id(get_transition(1), 1, -1);
    assert_refused(CS_ERR_NOT_ENCAPSULATING);

    cs_set_tr_in_out_id(get_transition(1), -1, 2);
    assert_refused(CS_ERR_NOT_ENCAPSULATING);
}

/**
 * An exit is reached from the state itself, from its entry or from inside, but not from outside.
 */
static void test_exits(void) {
    cs_support_add_transition(sm, 5, 2, -2, always);
    cs_support_add_transition(sm, 6, -2, -2, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));

    cs_support_add_transition(sm, 7, 1, -2, always);
    assert_refused(CS_ERR_INVALID_EXIT);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_right_machine);
    RUN_TEST(test_empty_machine);
    RUN_TEST(test_change_needs_check);
    RUN_TEST(test_invalid_ids);
    RUN_TEST(test_duplicate_ids);
    RUN_TEST(test_ids_with_same_first_byte);
    RUN_TEST(test_unknown_states);
    RUN_TEST(test_initial_transition);
    RUN_TEST(test_final_transitions);
    RUN_TEST(test_encapsulation_zero);
    RUN_TEST(test_interrupts);
    RUN_TEST(test_missing_functions);
    RUN_TEST(test_parents);
    RUN_TEST(test_parent_loop);
    RUN_TEST(test_inferred_parents);
    RUN_TEST(test_inferred_without_entry);
    RUN_TEST(test_not_encapsulating);
    RUN_TEST(test_exits);

    return UNITY_END();
}
