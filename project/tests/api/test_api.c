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

#include <stdio.h>
#include <string.h>

#include "corstate/corstate.h"
#include "support/support.h"
#include "unity.h"

/**
 * Forget the calls before each test.
 */
void setUp(void) { clearLog(); }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Action of the states of the machines built by hand.
 */
static void innerAction(void) { addToLog("action"); }

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int innerEvaluation(void) { return 1; }

/**
 * Write in the user data the number of the state entered.
 * @param sm The machine that reports.
 * @param event The event.
 * @param userData The text to complete.
 */
static void keepStates(const StateMachine* sm, const CsEvent* event, void* userData) {
    char* text = (char*)userData;

    if (event->m_type == CS_EVENT_STATE_ENTERED) {
        size_t length = strlen(text);
        snprintf(text + length, 64 - length, "%d", event->m_stateId);
    }
}

/**
 * A machine built by hand runs from its initial transition to its final one.
 */
static void testRunSimpleSM(void) {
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
    TEST_ASSERT_EQUAL_STRING("action", getLog());

    csFreeStateMachine(&sm);
}

/**
 * The machine of test_1.json is loaded, finds its functions in this program, and runs to its end.
 */
static void testLoadJSONFile(void) {
    StateMachine* sm = csCreateStateMachine("SM1");
    char states[64] = "";

    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_1.json", true), csGetError(sm)->m_message);
    csSetReportHandler(sm, keepStates, states);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("01", states);

    csFreeStateMachine(&sm);
}

/**
 * The machine of test_2.json is loaded, and gets blocked in the inner state s3 (D1, D2): its transition t7 is not an
 * interrupt, so it waits for the end of the inner machine.
 */
static void testLoadJSONFile2(void) {
    StateMachine* sm = csCreateStateMachine("SM1");
    char states[64] = "";

    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_2.json", false), csGetError(sm)->m_message);
    csSetReportHandler(sm, keepStates, states);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(3, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "s3"));
    TEST_ASSERT_EQUAL_STRING("0123", states);

    csFreeStateMachine(&sm);
}

/**
 * Two machines loaded from the same or another file, and stepped in turn, run as if each was alone (B19). One ends, the
 * other gets blocked, and a stop reaches the third only.
 */
static void testSeveralMachines(void) {
    StateMachine* sm1 = csCreateStateMachine("SM1");
    StateMachine* sm2 = csCreateStateMachine("SM2");
    StateMachine* sm3 = csCreateStateMachine("SM3");
    char states[3][64] = {"", "", ""};

    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csLoadJSONFile(sm1, CS_TEST_DATA_DIR "/test_1.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csLoadJSONFile(sm2, CS_TEST_DATA_DIR "/test_2.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csLoadJSONFile(sm3, CS_TEST_DATA_DIR "/test_1.json", false));
    csSetReportHandler(sm1, keepStates, states[0]);
    csSetReportHandler(sm2, keepStates, states[1]);
    csSetReportHandler(sm3, keepStates, states[2]);

    for (int i = 0; i < 10; i++) {
        csStep(sm1);
        csStep(sm2);
        csStep(sm3);
        csStop(sm3);
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm1));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm2));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm3));
    TEST_ASSERT_EQUAL_STRING("01", states[0]);
    TEST_ASSERT_EQUAL_STRING("0123", states[1]);
    TEST_ASSERT_EQUAL_STRING("0", states[2]);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm1)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, csGetError(sm2)->m_code);

    csFreeStateMachine(&sm2);
    csRestart(sm1);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm1));
    csFreeStateMachine(&sm1);
    csFreeStateMachine(&sm3);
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
    RUN_TEST(testSeveralMachines);

    return UNITY_END();
}
