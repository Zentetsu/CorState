/*
 * File: test_stateMachine.c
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

#include "machine/stateMachine.h"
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
static void testCreateStateMachineInstance(void) {
    StateMachine* sm = csCreateStateMachine("SM1");

    TEST_ASSERT_NOT_NULL(sm);
    TEST_ASSERT_EQUAL_STRING("SM1", csGetName(sm));
    TEST_ASSERT_NOT_NULL(sm->m_states);
    TEST_ASSERT_NOT_NULL(sm->m_transitions);
    TEST_ASSERT_NOT_NULL(sm->m_statesStack);
    TEST_ASSERT_NOT_NULL(sm->m_spareStack);
    TEST_ASSERT_NULL(sm->m_data);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("", csGetError(sm)->m_message);

    csFreeStateMachine(&sm);

    TEST_ASSERT_NULL(sm);
}

/**
 * A state added is found by its ID.
 */
static void testAddStateToSM(void) {
    StateMachine* sm = csCreateStateMachine("SM1");
    State* st = csCreateState(4);
    int key = 4;

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddState(sm, st));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddState(sm, NULL));
    TEST_ASSERT_EQUAL_INT(1, getDictSize(sm->m_states));
    TEST_ASSERT_EQUAL_PTR(st, getFromDictKey(sm->m_states, &key));

    csFreeStateMachine(&sm);
}

/**
 * A transition added is found by its ID.
 */
static void testAddTransitionToSM(void) {
    StateMachine* sm = csCreateStateMachine("SM1");
    Transition* tr = csCreateTransition(4);
    int key = 4;

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddTransition(sm, tr));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddTransition(sm, NULL));
    TEST_ASSERT_EQUAL_INT(1, getDictSize(sm->m_transitions));
    TEST_ASSERT_EQUAL_PTR(tr, getFromDictKey(sm->m_transitions, &key));

    csFreeStateMachine(&sm);
}

/**
 * Two machines can use the same IDs (B19).
 */
static void testTwoMachines(void) {
    StateMachine* sm1 = csCreateStateMachine("SM1");
    StateMachine* sm2 = csCreateStateMachine("SM2");
    State* st1 = csCreateState(1);
    State* st2 = csCreateState(1);
    int key = 1;

    csAddState(sm1, st1);
    csAddState(sm2, st2);

    TEST_ASSERT_EQUAL_PTR(st1, getFromDictKey(sm1->m_states, &key));
    TEST_ASSERT_EQUAL_PTR(st2, getFromDictKey(sm2->m_states, &key));

    csFreeStateMachine(&sm1);
    csFreeStateMachine(&sm2);
}

/**
 * A state or a transition belongs to one machine, once: adding it again, to this machine or to another one, is refused, and it
 * can only be freed by removing it.
 */
static void testOneOwner(void) {
    StateMachine* sm1 = csCreateStateMachine("SM1");
    StateMachine* sm2 = csCreateStateMachine("SM2");
    State* state = csCreateState(1);
    Transition* transition = csCreateTransition(1);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csAddState(sm1, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csAddTransition(sm1, transition));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, csAddState(sm1, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, csAddState(sm2, state));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, csAddTransition(sm1, transition));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_ALREADY_ADDED, csAddTransition(sm2, transition));
    TEST_ASSERT_EQUAL_INT(1, getDictSize(sm1->m_states));
    TEST_ASSERT_EQUAL_INT(1, getDictSize(sm1->m_transitions));

    csFreeState(&state);
    csFreeTransition(&transition);
    TEST_ASSERT_EQUAL_PTR(state, findState(sm1, 1));
    TEST_ASSERT_EQUAL_INT(1, csGetTrID(transition));

    csRemoveState(sm1, 1);
    csRemoveTransition(sm1, 1);
    TEST_ASSERT_EQUAL_INT(0, getDictSize(sm1->m_states));
    csFreeStateMachine(&sm1);
    csFreeStateMachine(&sm2);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreateStateMachineInstance);
    RUN_TEST(testAddStateToSM);
    RUN_TEST(testAddTransitionToSM);
    RUN_TEST(testTwoMachines);
    RUN_TEST(testOneOwner);

    return UNITY_END();
}
