/*
 * File: test_parents.c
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

#include <pthread.h>
#include <string.h>

#include "integrity/parents.h"
#include "support/support.h"
#include "unity.h"

static StateMachine* sm = NULL;

/**
 * Create a machine before each test.
 */
void setUp(void) { sm = csCreateStateMachine("parents"); }

/**
 * Free the machine after each test.
 */
void tearDown(void) { csFreeStateMachine(&sm); }

/**
 * Build a machine of three levels without parents: 1 -> 2 { 3 { 4 -> 5 } }, and the state 6 that nothing reaches.
 */
static void buildThreeLevels(void) {
    for (int id = 1; id <= 6; id++) {
        addState(sm, id, CS_NO_ID, id == 2 || id == 3, NULL);
    }

    addTransition(sm, 0, CS_INITIAL, 1, NULL);
    addTransition(sm, 1, 1, 2, NULL);
    addTransition(sm, 2, -2, 3, NULL);
    addTransition(sm, 3, -3, 4, NULL);
    addTransition(sm, 4, 4, 5, NULL);
    addTransition(sm, 5, 5, -3, NULL);
    addTransition(sm, 6, 3, -2, NULL);
    addTransition(sm, 7, 2, CS_FINAL, NULL);
}

/**
 * The container of each state is found at any depth, and a state never reached is at the top level.
 */
static void testInferParents(void) {
    const int parents[] = {CS_NO_ID, CS_NO_ID, 2, 3, 3, CS_NO_ID};

    buildThreeLevels();
    TEST_ASSERT_FALSE(hasParents(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, inferParents(sm));
    TEST_ASSERT_TRUE(hasParents(sm));

    for (int id = 1; id <= 6; id++) {
        TEST_ASSERT_EQUAL_INT(parents[id - 1], findState(sm, id)->m_parentId);
    }
}

/**
 * A state reached at two levels is refused, and the message asks for parent keys.
 */
static void testAmbiguousParent(void) {
    buildThreeLevels();
    addTransition(sm, 8, 1, 4, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_AMBIGUOUS_PARENT, inferParents(sm));
    TEST_ASSERT_EQUAL_INT(4, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "add `parent` keys"));
}

/**
 * Inferred parents are forgotten before a new check, given ones are not.
 */
static void testForgetInferredParents(void) {
    buildThreeLevels();
    inferParents(sm);
    TEST_ASSERT_TRUE(strlen(getParentAdvice(sm)) > 0);

    forgetInferredParents(sm);
    TEST_ASSERT_FALSE(hasParents(sm));
    TEST_ASSERT_EQUAL_STRING("", getParentAdvice(sm));

    csSetStParent(findState(sm, 3), 2);
    forgetInferredParents(sm);
    TEST_ASSERT_EQUAL_INT(2, findState(sm, 3)->m_parentId);
}

/**
 * A state is inside all its containers, but not inside itself nor its neighbours.
 */
static void testIsInside(void) {
    buildThreeLevels();
    inferParents(sm);

    TEST_ASSERT_TRUE(isInside(sm, 4, 3));
    TEST_ASSERT_TRUE(isInside(sm, 4, 2));
    TEST_ASSERT_FALSE(isInside(sm, 4, 4));
    TEST_ASSERT_FALSE(isInside(sm, 4, 5));
    TEST_ASSERT_FALSE(isInside(sm, 2, 3));
    TEST_ASSERT_FALSE(isInside(sm, 1, 2));
}

/**
 * The depth is the number of containers.
 */
static void testGetDepth(void) {
    buildThreeLevels();
    inferParents(sm);

    TEST_ASSERT_EQUAL_INT(0, getDepth(sm, 2));
    TEST_ASSERT_EQUAL_INT(1, getDepth(sm, 3));
    TEST_ASSERT_EQUAL_INT(2, getDepth(sm, 5));
}

/**
 * Check a machine.
 * @param argument Receives the error code.
 * @return NULL.
 */
static void* checkInThread(void* argument) {
    *(CsError*)argument = inferParents(sm);

    return NULL;
}

/**
 * The parents of a long chain of states are worked out on a small stack: its length does not depend on the file.
 */
static void testLongChain(void) {
    pthread_attr_t attributes;
    pthread_t thread;
    CsError error = CS_ERR_BLOCKED;

    for (int id = 1; id <= 3000; id++) {
        addState(sm, id, CS_NO_ID, false, NULL);
        addTransition(sm, id, id == 1 ? CS_INITIAL : id - 1, id, NULL);
    }

    pthread_attr_init(&attributes);
    TEST_ASSERT_EQUAL_INT(0, pthread_attr_setstacksize(&attributes, 128 * 1024));
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, &attributes, checkInThread, &error));
    pthread_join(thread, NULL);
    pthread_attr_destroy(&attributes);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, error);
    TEST_ASSERT_TRUE(findState(sm, 3000)->m_parentInferred);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testInferParents);
    RUN_TEST(testAmbiguousParent);
    RUN_TEST(testForgetInferredParents);
    RUN_TEST(testIsInside);
    RUN_TEST(testGetDepth);
    RUN_TEST(testLongChain);

    return UNITY_END();
}
