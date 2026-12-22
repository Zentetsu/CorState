/*
 * File: test_integrity.c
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

#include "integrity/integrity.h"
#include "support/support.h"
#include "unity.h"

static StateMachine* sm = NULL;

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
    sm = csCreateStateMachine("integrity");
    addState(sm, 1, CS_NO_ID, false, rest);
    addState(sm, 2, CS_NO_ID, true, rest);
    addState(sm, 3, 2, false, rest);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, 2, always);
    addTransition(sm, 2, -2, 3, always);
    addTransition(sm, 3, 3, -2, always);
    addTransition(sm, 4, 2, CS_FINAL, always);
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { csFreeStateMachine(&sm); }

/**
 * Check that the machine is refused, with a message, and that it cannot run.
 * @param error The error code expected.
 */
static void assertRefused(CsError error) {
    TEST_ASSERT_EQUAL_HEX(error, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(error, csGetError(sm)->m_code);
    TEST_ASSERT_TRUE(strlen(csGetError(sm)->m_message) > 0);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, csGetError(sm)->m_code);
}

/**
 * Get a transition of the machine.
 * @param id The ID of the transition.
 * @return The transition.
 */
static Transition* getTransition(int id) { return (Transition*)getFromDictKey(sm->m_transitions, &id); }

/**
 * A right machine is accepted, with strict too, and is ready.
 */
static void testRightMachine(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
    TEST_ASSERT_TRUE(sm->m_ready);
    TEST_ASSERT_EQUAL_INT(2, getListSize(sm->m_spareStack));
}

/**
 * An empty machine has no initial transition.
 */
static void testEmptyMachine(void) {
    emptyStateMachine(sm);
    assertRefused(CS_ERR_INITIAL_TRANSITION);
}

/**
 * Any change asks for a new check.
 */
static void testChangeNeedsCheck(void) {
    csCheckStateMachineIntegrity(sm, false);
    addState(sm, 4, CS_NO_ID, false, rest);
    TEST_ASSERT_FALSE(sm->m_ready);

    csCheckStateMachineIntegrity(sm, false);
    csRemoveState(sm, 4);
    TEST_ASSERT_FALSE(sm->m_ready);

    csCheckStateMachineIntegrity(sm, false);
    addTransition(sm, 5, 1, CS_FINAL, always);
    TEST_ASSERT_FALSE(sm->m_ready);

    csCheckStateMachineIntegrity(sm, false);
    csRemoveTransition(sm, 5);
    TEST_ASSERT_FALSE(sm->m_ready);
}

/**
 * An ID outside 0 to CS_MAX_ID is refused, for a state and for a transition.
 */
static void testInvalidIDs(void) {
    addState(sm, -5, CS_NO_ID, false, rest);
    assertRefused(CS_ERR_INVALID_ID);
    csRemoveState(sm, -5);

    addTransition(sm, 2147483647, 1, CS_FINAL, always);
    assertRefused(CS_ERR_INVALID_ID);
}

/**
 * Two states or two transitions with the same ID are refused.
 */
static void testDuplicateIDs(void) {
    addState(sm, 1, CS_NO_ID, false, rest);
    assertRefused(CS_ERR_DUPLICATE_STATE);
    csRemoveState(sm, 1);

    addTransition(sm, 1, 1, CS_FINAL, always);
    assertRefused(CS_ERR_DUPLICATE_TRANSITION);
}

/**
 * IDs that share their first byte are not duplicates.
 */
static void testIDsWithSameFirstByte(void) {
    addState(sm, 0, CS_NO_ID, false, rest);
    addState(sm, 256, CS_NO_ID, false, rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
}

/**
 * A transition from or to a state that does not exist is refused, also with the smallest integer as an end.
 */
static void testUnknownStates(void) {
    csSetTrInOutID(getTransition(1), 9, 2);
    assertRefused(CS_ERR_UNKNOWN_STATE);
    csSetTrInOutID(getTransition(1), 1, -9);
    assertRefused(CS_ERR_UNKNOWN_STATE);
    csSetTrInOutID(getTransition(1), INT_MIN, 2);
    assertRefused(CS_ERR_UNKNOWN_STATE);
    csSetTrInOutID(getTransition(1), 1, CS_INITIAL);
    assertRefused(CS_ERR_UNKNOWN_STATE);
}

/**
 * There must be exactly one initial transition, to a state.
 */
static void testInitialTransition(void) {
    addTransition(sm, 5, CS_INITIAL, 1, always);
    assertRefused(CS_ERR_INITIAL_TRANSITION);

    csSetTrInOutID(getTransition(5), 1, CS_FINAL);
    csSetTrInOutID(getTransition(0), CS_INITIAL, -2);
    assertRefused(CS_ERR_INITIAL_TRANSITION);
}

/**
 * Any number of final transitions is accepted, and exactly one with strict (D3).
 */
static void testFinalTransitions(void) {
    addTransition(sm, 5, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, csCheckStateMachineIntegrity(sm, true));

    csRemoveTransition(sm, 4);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));

    csRemoveTransition(sm, 5);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, csCheckStateMachineIntegrity(sm, true));
}

/**
 * An encapsulating state cannot have the ID 0.
 */
static void testEncapsulationZero(void) {
    addState(sm, 0, CS_NO_ID, true, rest);
    assertRefused(CS_ERR_ENCAPSULATION_ZERO);
}

/**
 * An interrupt starts at an encapsulating state: not at a plain one, nor at an entry, nor at the beginning.
 */
static void testInterrupts(void) {
    csSetTrInterrupt(getTransition(4), true);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));

    for (int id = 0; id <= 2; id++) {
        csSetTrInterrupt(getTransition(id), true);
        assertRefused(CS_ERR_INVALID_INTERRUPT);
        csSetTrInterrupt(getTransition(id), false);
    }
}

/**
 * Every state without action and every transition without evaluation is listed (B13).
 */
static void testMissingFunctions(void) {
    csSetStAction(findState(sm, 1), NULL);
    csSetStName(findState(sm, 1), "idle");
    csSetStAction(findState(sm, 3), NULL);
    csSetEvaluation(getTransition(4), NULL);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "state 1 (idle), state 3 (unnamed), transition 4"));
}

/**
 * The parents given exist, and are exactly the encapsulating states.
 */
static void testParents(void) {
    csSetStParent(findState(sm, 1), 9);
    assertRefused(CS_ERR_INVALID_PARENT);

    csSetStParent(findState(sm, 1), 3);
    assertRefused(CS_ERR_INVALID_PARENT);

    csSetStParent(findState(sm, 1), CS_NO_ID);
    csSetStEncapsulatedModule(findState(sm, 1), 1);
    assertRefused(CS_ERR_INVALID_PARENT);
    TEST_ASSERT_NULL(strstr(csGetError(sm)->m_message, "add `parent` keys"));
}

/**
 * States that contain each other, or themselves, are refused.
 */
static void testParentLoop(void) {
    csSetStParent(findState(sm, 2), 2);
    assertRefused(CS_ERR_PARENT_LOOP);

    csSetStParent(findState(sm, 2), 3);
    csSetStEncapsulatedModule(findState(sm, 3), 1);
    assertRefused(CS_ERR_PARENT_LOOP);
}

/**
 * Without any parent given, they are inferred, and inferred again after a change.
 */
static void testInferredParents(void) {
    csSetStParent(findState(sm, 3), CS_NO_ID);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_INT(2, findState(sm, 3)->m_parentId);

    addState(sm, 4, CS_NO_ID, false, rest);
    csSetTrInOutID(getTransition(3), 3, 4);
    addTransition(sm, 5, 4, -2, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_EQUAL_INT(2, findState(sm, 4)->m_parentId);
}

/**
 * Without any parent given, an encapsulating state needs an entry, and the message suggests parent keys.
 */
static void testInferredWithoutEntry(void) {
    csSetStParent(findState(sm, 3), CS_NO_ID);
    csRemoveTransition(sm, 2);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_PARENT, csCheckStateMachineIntegrity(sm, false));
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "add `parent` keys"));
}

/**
 * The opposite of an ID is used with an encapsulating state only.
 */
static void testNotEncapsulating(void) {
    csSetTrInOutID(getTransition(1), 1, -1);
    assertRefused(CS_ERR_NOT_ENCAPSULATING);

    csSetTrInOutID(getTransition(1), -1, 2);
    assertRefused(CS_ERR_NOT_ENCAPSULATING);
}

/**
 * An exit is reached from the state itself, from its entry or from inside, but not from outside.
 */
static void testExits(void) {
    addTransition(sm, 5, 2, -2, always);
    addTransition(sm, 6, -2, -2, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));

    addTransition(sm, 7, 1, -2, always);
    assertRefused(CS_ERR_INVALID_EXIT);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testRightMachine);
    RUN_TEST(testEmptyMachine);
    RUN_TEST(testChangeNeedsCheck);
    RUN_TEST(testInvalidIDs);
    RUN_TEST(testDuplicateIDs);
    RUN_TEST(testIDsWithSameFirstByte);
    RUN_TEST(testUnknownStates);
    RUN_TEST(testInitialTransition);
    RUN_TEST(testFinalTransitions);
    RUN_TEST(testEncapsulationZero);
    RUN_TEST(testInterrupts);
    RUN_TEST(testMissingFunctions);
    RUN_TEST(testParents);
    RUN_TEST(testParentLoop);
    RUN_TEST(testInferredParents);
    RUN_TEST(testInferredWithoutEntry);
    RUN_TEST(testNotEncapsulating);
    RUN_TEST(testExits);

    return UNITY_END();
}
