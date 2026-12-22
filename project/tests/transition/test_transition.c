/*
 * File: test_transition.c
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

#include "machine/transition.h"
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
 * Give an evaluation result other than 0 and 1.
 * @return 2.
 */
static int innerEvaluation(void) { return 2; }

/**
 * A new transition has its ID and nothing else.
 */
static void testCreateTransitionInstance(void) {
    Transition* tr = csCreateTransition(7);

    TEST_ASSERT_NOT_NULL(tr);
    TEST_ASSERT_EQUAL_INT(7, csGetTrID(tr));
    TEST_ASSERT_NULL(tr->m_evaluation);
    TEST_ASSERT_FALSE(tr->m_interrupt);

    csFreeTransition(&tr);

    TEST_ASSERT_NULL(tr);
}

/**
 * Each setter reaches its field.
 */
static void testSetTransition(void) {
    Transition* tr = csCreateTransition(1);
    int idIn = 0;
    int idOut = 0;

    csSetTrInOutID(tr, CS_INITIAL, CS_FINAL);
    csSetTrInterrupt(tr, true);
    csGetTrInOutID(tr, &idIn, &idOut);

    TEST_ASSERT_EQUAL_INT(CS_INITIAL, idIn);
    TEST_ASSERT_EQUAL_INT(CS_FINAL, idOut);
    TEST_ASSERT_TRUE(tr->m_interrupt);

    csFreeTransition(&tr);
}

/**
 * The result of the evaluation is given as it is, and is 0 without evaluation.
 */
static void testEvaluate(void) {
    Transition* tr = csCreateTransition(1);

    TEST_ASSERT_EQUAL_INT(0, evaluate(tr));

    csSetEvaluation(tr, innerEvaluation);
    TEST_ASSERT_EQUAL_INT(2, evaluate(tr));

    csFreeTransition(&tr);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testCreateTransitionInstance);
    RUN_TEST(testSetTransition);
    RUN_TEST(testEvaluate);

    return UNITY_END();
}
