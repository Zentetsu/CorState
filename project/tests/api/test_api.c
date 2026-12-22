/*
 * File: test_api.c
 * Created Date: Sunday, December 22nd 2024, 2:11:57 pm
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
 * Copyright (c) 2024 Zentetsu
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

#include "corstate/corstate.h"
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
 * Do nothing.
 */
static void innerAction(void) {}

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int innerEvaluation(void) { return 1; }

/**
 * A machine built by hand runs from its initial transition to its final one. Ignored until the engine exists: remove
 * the first line then.
 */
static void testRunSimpleSM(void) {
    TEST_IGNORE_MESSAGE("csCheckStateMachineIntegrity and csStart are stubs");

    StateMachine* sm = csCreateStateMachine("SM1");
    State* st = csCreateState(0);
    Transition* tr1 = csCreateTransition(0);
    Transition* tr2 = csCreateTransition(1);

    csSetStAction(st, innerAction);
    csSetTrInOutID(tr1, CS_INITIAL, csGetStID(st));
    csSetEvaluation(tr1, innerEvaluation);
    csSetTrInOutID(tr2, csGetStID(st), CS_FINAL);
    csSetEvaluation(tr2, innerEvaluation);

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddState(sm, st));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddTransition(sm, tr1));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddTransition(sm, tr2));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));

    csFreeStateMachine(&sm);
}

/**
 * The machine of test_1.json is loaded and runs to its end. Ignored until the loader exists: remove the first line
 * then.
 */
static void testLoadJSONFile(void) {
    TEST_IGNORE_MESSAGE("csLoadJSONFile and csStart are stubs");

    StateMachine* sm = csCreateStateMachine("SM1");

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_1.json", false));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));

    csFreeStateMachine(&sm);
}

/**
 * The machine of test_2.json is loaded, and gets blocked in the inner state s3 (D1, D2): its transition t7 is not an
 * interrupt, so it waits for the end of the inner machine. Ignored until the loader exists: remove the first line then.
 */
static void testLoadJSONFile2(void) {
    TEST_IGNORE_MESSAGE("csLoadJSONFile and csStart are stubs");

    StateMachine* sm = csCreateStateMachine("SM1");

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_2.json", false));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(3, csGetError(sm)->m_stateId);

    csFreeStateMachine(&sm);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testRunSimpleSM);
    RUN_TEST(testLoadJSONFile);
    RUN_TEST(testLoadJSONFile2);

    return UNITY_END();
}
