/*
 * File: test_engine.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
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
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "engine/engine.h"
#include "support/support.h"
#include "unity.h"

static StateMachine* sm = NULL;
static int answer = 0;
static int evaluationCount = 0;
static atomic_bool isActionRunning;
static atomic_bool isStopSent;
static atomic_bool isStoppingOver;

/**
 * Create a machine and forget the calls before each test.
 */
void setUp(void) {
    sm = csCreateStateMachine("engine");
    answer = 0;
    evaluationCount = 0;
    clearLog();
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { csFreeStateMachine(&sm); }

/**
 * Action of the state 1.
 */
static void act1(void) { addToLog("1"); }

/**
 * Action of the state 2.
 */
static void act2(void) { addToLog("2"); }

/**
 * Action of the state 3.
 */
static void act3(void) { addToLog("3"); }

/**
 * Action of the state 4.
 */
static void act4(void) { addToLog("4"); }

/**
 * An action that requests a stop, as a robot that sees a problem.
 */
static void actAndStop(void) {
    addToLog("stop");
    csStop(sm);
}

/**
 * An action that lasts until the other thread has requested a stop.
 */
static void actUntilStopped(void) {
    addToLog("begin");
    atomic_store(&isActionRunning, true);
    while (!atomic_load(&isStopSent)) {
    }
    addToLog("end");
}

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * Give an evaluation that is never true.
 * @return 0.
 */
static int never(void) { return 0; }

/**
 * Give the answer chosen by the test, and count the call.
 * @return The answer.
 */
static int ask(void) {
    evaluationCount++;
    return answer;
}

/**
 * Request a stop, and be true.
 * @return 1.
 */
static int stopAndGo(void) {
    csStop(sm);
    return 1;
}

/**
 * Check the machine, which must be accepted.
 */
static void check(void) { TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false)); }

/**
 * Build a machine with two levels: 1 -> 2 { 3 } -> 4 -> end.
 */
static void buildNested(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addState(sm, 2, CS_NO_ID, true, act2);
    addState(sm, 3, 2, false, act3);
    addState(sm, 4, CS_NO_ID, false, act4);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, 2, always);
    addTransition(sm, 2, -2, 3, always);
    addTransition(sm, 3, 3, -2, always);
    addTransition(sm, 4, 2, 4, always);
    addTransition(sm, 5, 4, CS_FINAL, always);
}

/**
 * Build the state 1 and, inside it, the states 2 then 3, one in the other, and a jump from the state 4 to the state 3.
 * @param action The action of the state 2, in the middle of the jump.
 */
static void buildJump(void (*action)(void)) {
    addState(sm, 4, CS_NO_ID, false, act4);
    addState(sm, 1, CS_NO_ID, true, act1);
    addState(sm, 2, 1, true, action);
    addState(sm, 3, 2, false, act3);
    addTransition(sm, 0, CS_INITIAL, 4, always);
    addTransition(sm, 1, 4, 3, always);
    addTransition(sm, 2, 3, CS_FINAL, always);
}

/**
 * Write an event in the log.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData Not used.
 */
static void logEvent(const StateMachine* machine, const CsEvent* event, void* userData) {
    const char* names[] = {"transition", "entered", "inner", "end", "error"};
    char text[64];

    snprintf(text, sizeof(text), "%s(%d,%d)", names[event->m_type], event->m_transitionId, event->m_stateId);
    addToLog(text);
}

/**
 * Each step takes one transition and gives the status, and the exit of the inner machine is a step without action (B1,
 * B2, B7, B8).
 */
static void testOneTransitionPerStep(void) {
    const char* logs[] = {"1", "1 2", "1 2 3", "1 2 3", "1 2 3 4"};

    buildNested();
    check();

    for (int i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
        TEST_ASSERT_EQUAL_STRING(logs[i], getLog());
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("1 2 3 4", getLog());
}

/**
 * csStart does exactly what the steps do one by one, reports included (B2).
 */
static void testStartEqualsSteps(void) {
    char steps[1024];

    buildNested();
    check();
    csSetReportHandler(sm, logEvent, NULL);

    while (csStep(sm) == CS_STATUS_RUNNING) {
    }
    snprintf(steps, sizeof(steps), "%s", getLog());

    clearLog();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING(steps, getLog());
}

/**
 * The machine reports each transition, state entered, inner machine finished, and its end (B17).
 */
static void testEvents(void) {
    buildNested();
    check();
    csSetReportHandler(sm, logEvent, NULL);
    csStart(sm);

    TEST_ASSERT_EQUAL_STRING(
        "transition(0,-1) entered(-1,1) 1 transition(1,1) entered(-1,2) 2 transition(2,2) entered(-1,3) 3 transition(3,3) inner(-1,2) transition(4,2) entered(-1,4) 4 transition(5,4) end(-1,-1)",
        getLog());
}

/**
 * An evaluation is called once per step, and any value other than 0 is true (B5, B6).
 */
static void testEvaluationOnce(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, CS_FINAL, ask);
    addTransition(sm, 2, 1, 1, always);
    check();

    csStep(sm);
    TEST_ASSERT_EQUAL_INT(0, evaluationCount);
    csStep(sm);
    TEST_ASSERT_EQUAL_INT(1, evaluationCount);
    TEST_ASSERT_EQUAL_STRING("1 1", getLog());

    answer = -2;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(2, evaluationCount);
}

/**
 * A blocked state is an error that gives its ID and its name, and is reported (D1).
 */
static void testBlocked(void) {
    csSetStName(addState(sm, 1, CS_NO_ID, false, act1), "idle");
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, CS_FINAL, never);
    check();
    csStep(sm);
    csSetReportHandler(sm, logEvent, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(1, csGetError(sm)->m_stateId);
    TEST_ASSERT_NOT_NULL(strstr(csGetError(sm)->m_message, "idle"));
    TEST_ASSERT_EQUAL_STRING("1 error(-1,1)", getLog());
}

/**
 * A false initial transition is an error without state (D1).
 */
static void testBlockedAtOnce(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, never);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("", getLog());
}

/**
 * After the end or an error, a step calls nothing and gives the same result ("Exact order", point 6).
 */
static void testStepAfterEnd(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, CS_FINAL, ask);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    answer = 1;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_INT(1, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_INT(1, evaluationCount);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(2, evaluationCount);
    TEST_ASSERT_EQUAL_STRING("1 1", getLog());
}

/**
 * Starting again begins from the initial transition, after an end, an error, or in the middle of an inner machine (B15).
 */
static void testStartAgain(void) {
    buildNested();
    check();

    for (int steps = 0; steps <= 6; steps++) {
        for (int i = 0; i < steps; i++) {
            csStep(sm);
        }

        clearLog();
        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
        TEST_ASSERT_EQUAL_STRING("1 2 3 4", getLog());
        csRestart(sm);
    }

    csSetEvaluation((Transition*)getFromDictIndex(sm->m_transitions, 5), ask);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    csRestart(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csGetError(sm)->m_code);
    clearLog();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("1", getLog());
}

/**
 * A machine that was not checked, or that changed since, does not run.
 */
static void testNotChecked(void) {
    buildNested();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, csGetError(sm)->m_code);

    check();
    csStep(sm);
    csStep(sm);
    csRemoveState(sm, 2);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_STRING("1 2", getLog());
}

/**
 * Interrupts are tried first, outermost state first, and leave every level inside (D2, B9).
 */
static void testInterrupts(void) {
    buildJump(act2);
    csSetTrInterrupt(addTransition(sm, 3, 2, CS_FINAL, ask), true);
    csSetTrInterrupt(addTransition(sm, 4, 1, 4, ask), true);
    check();
    csStep(sm);
    csStep(sm);
    csSetReportHandler(sm, logEvent, NULL);
    answer = 1;
    csStep(sm);

    TEST_ASSERT_EQUAL_STRING("4 1 2 3 transition(4,3) entered(-1,4) 4", getLog());
    TEST_ASSERT_EQUAL_INT(1, evaluationCount);
    TEST_ASSERT_EQUAL_INT(1, getListSize(sm->m_statesStack));
}

/**
 * An interrupt X -> -X that stays true ends the inner machine once, then lets X be left (D2).
 */
static void testInterruptToOwnExit(void) {
    buildNested();
    csSetTrInterrupt(addTransition(sm, 6, 2, -2, always), true);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1 2 4", getLog());
}

/**
 * Jumping in enters every level crossed, outermost first, and the end is possible from inside (B11, B12).
 */
static void testJumpIn(void) {
    buildJump(act2);
    check();

    csStep(sm);
    csStep(sm);
    TEST_ASSERT_EQUAL_STRING("4 1 2 3", getLog());
    TEST_ASSERT_EQUAL_INT(3, getListSize(sm->m_statesStack));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(0, getListSize(sm->m_statesStack));
}

/**
 * A stop requested before the start ends it at once, before the initial transition is tried, and the start after that
 * one runs normally (B16).
 */
static void testStopBeforeStart(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, ask);
    addTransition(sm, 1, 1, CS_FINAL, always);
    csStop(sm);
    check();
    answer = 1;
    csSetReportHandler(sm, logEvent, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(0, evaluationCount);
    TEST_ASSERT_EQUAL_STRING("end(-1,-1)", getLog());

    csSetReportHandler(sm, NULL, NULL);
    clearLog();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1", getLog());
}

/**
 * A stop requested between two steps is taken by the next one, which calls nothing, also after csRestart (B16).
 */
static void testStopBetweenSteps(void) {
    buildNested();
    check();
    csStep(sm);
    csStop(sm);
    csRestart(sm);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("1", getLog());

    csRestart(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", getLog());
}

/**
 * A stop requested by an action in the middle of a jump keeps the levels below from being entered, and the step gives
 * the end (B16).
 */
static void testStopInJump(void) {
    buildJump(actAndStop);
    check();

    csStep(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("4 1 stop", getLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("4 1 stop", getLog());
}

/**
 * Request a stop when a state is entered.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData Not used.
 */
static void stopWhenEntered(const StateMachine* machine, const CsEvent* event, void* userData) {
    if (event->m_type == CS_EVENT_STATE_ENTERED) {
        csStop(sm);
    }
}

/**
 * A stop requested while the entry in a state is reported comes before the action, which is not called (B16).
 */
static void testStopInReport(void) {
    buildNested();
    check();
    csSetReportHandler(sm, stopWhenEntered, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("", getLog());
}

/**
 * Request a stop while the first end is reported.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData Not used.
 */
static void stopAtFirstEnd(const StateMachine* machine, const CsEvent* event, void* userData) {
    if (event->m_type == CS_EVENT_END && evaluationCount == 0) {
        evaluationCount++;
        csStop(sm);
    }
}

/**
 * A stop requested while the end is reported is not lost: the machine has already ended, so it ends the next start before
 * anything is called, and the start after that one runs normally (B16).
 */
static void testStopInEndReport(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, CS_FINAL, always);
    check();
    csSetReportHandler(sm, stopAtFirstEnd, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1", getLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1", getLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", getLog());
}

/**
 * An action that tries to put the machine back at its start, in the middle of a jump.
 */
static void actAndRestart(void) {
    addToLog("restart");
    csRestart(sm);
}

/**
 * csRestart from an action, in the middle of a jump into three levels, changes nothing (B21): the jump goes on, and the next
 * step takes the transition of the state reached, not one of a machine that is half restarted.
 */
static void testRestartInJump(void) {
    addState(sm, 1, CS_NO_ID, true, act1);
    addState(sm, 2, 1, true, actAndRestart);
    addState(sm, 3, 2, false, act3);
    addTransition(sm, 0, CS_INITIAL, 3, always);
    addTransition(sm, 1, -1, 2, never);
    addTransition(sm, 2, -2, 3, never);
    addTransition(sm, 3, 3, -1, always);
    addTransition(sm, 4, 1, CS_FINAL, always);
    check();
    csSetReportHandler(sm, logEvent, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_STRING("transition(0,-1) entered(-1,1) 1 entered(-1,2) restart entered(-1,3) 3", getLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
}

/**
 * A stop requested during an evaluation, even a true one, calls neither the action nor another evaluation (B16).
 */
static void testStopInEvaluation(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, stopAndGo);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("", getLog());
}

/**
 * A stop requested after an error does not change the result, and ends the next start (B16, "Exact order", point 6).
 */
static void testStopAfterError(void) {
    addState(sm, 1, CS_NO_ID, false, act1);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    csStop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", getLog());
}

/**
 * Wait for the action to run, then request a stop.
 * @param argument Not used.
 * @return NULL.
 */
static void* stopFromThread(void* argument) {
    while (!atomic_load(&isActionRunning)) {
    }
    csStop(sm);
    atomic_store(&isStopSent, true);

    return NULL;
}

/**
 * A stop requested by another thread while an action runs lets it finish, then nothing more is called (B16).
 */
static void testStopFromThread(void) {
    pthread_t thread;

    atomic_store(&isActionRunning, false);
    atomic_store(&isStopSent, false);
    addState(sm, 1, CS_NO_ID, false, actUntilStopped);
    addState(sm, 2, CS_NO_ID, false, act2);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, 1, 2, ask);
    addTransition(sm, 2, 2, CS_FINAL, always);
    check();

    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, stopFromThread, NULL));
    CsStatus status = csStart(sm);
    pthread_join(thread, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, status);
    TEST_ASSERT_EQUAL_STRING("begin end", getLog());
    TEST_ASSERT_EQUAL_INT(0, evaluationCount);
}

/**
 * An action that does nothing.
 */
static void actNothing(void) {}

/**
 * Request stops without a pause, until told to finish. The order is relaxed on purpose: nothing but the stop request
 * itself is synchronized with the thread that runs the machine, so that ThreadSanitizer can see a race.
 * @param argument Not used.
 * @return NULL.
 */
static void* stopWithoutPause(void* argument) {
    while (!atomic_load_explicit(&isStoppingOver, memory_order_relaxed)) {
        csStop(sm);
    }

    return NULL;
}

/**
 * Stops requested by another thread at any point of the steps, the ends and the starts always end an endless machine, and
 * disturb nothing else (B16).
 */
static void testStopsAtAnyTime(void) {
    pthread_t thread;
    int finishedCount = 0;

    addState(sm, 1, CS_NO_ID, true, actNothing);
    addState(sm, 2, 1, false, actNothing);
    addTransition(sm, 0, CS_INITIAL, 1, always);
    addTransition(sm, 1, -1, 2, always);
    addTransition(sm, 2, 2, 2, always);
    addTransition(sm, 3, 1, CS_FINAL, always);
    check();

    atomic_store(&isStoppingOver, false);
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, stopWithoutPause, NULL));
    for (int i = 0; i < 1000; i++) {
        finishedCount += csStart(sm) == CS_STATUS_FINISHED && csGetError(sm)->m_code == CS_ERR_OK;
    }
    atomic_store_explicit(&isStoppingOver, true, memory_order_relaxed);
    pthread_join(thread, NULL);

    TEST_ASSERT_EQUAL_INT(1000, finishedCount);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testOneTransitionPerStep);
    RUN_TEST(testStartEqualsSteps);
    RUN_TEST(testEvents);
    RUN_TEST(testEvaluationOnce);
    RUN_TEST(testBlocked);
    RUN_TEST(testBlockedAtOnce);
    RUN_TEST(testStepAfterEnd);
    RUN_TEST(testStartAgain);
    RUN_TEST(testNotChecked);
    RUN_TEST(testInterrupts);
    RUN_TEST(testInterruptToOwnExit);
    RUN_TEST(testJumpIn);
    RUN_TEST(testStopBeforeStart);
    RUN_TEST(testStopBetweenSteps);
    RUN_TEST(testStopInJump);
    RUN_TEST(testStopInReport);
    RUN_TEST(testStopInEndReport);
    RUN_TEST(testRestartInJump);
    RUN_TEST(testStopInEvaluation);
    RUN_TEST(testStopAfterError);
    RUN_TEST(testStopFromThread);
    RUN_TEST(testStopsAtAnyTime);

    return UNITY_END();
}
