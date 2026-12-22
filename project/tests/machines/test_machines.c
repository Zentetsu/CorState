/*
 * File: test_machines.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include "corstate/corstate.h"
#include "unity.h"

#define THREAD_COUNT 8
#define ROUND_COUNT 50

/* What a thread does, and what it found. */
typedef struct Worker {
    int m_id;
    int m_errorCount;
} Worker;

static atomic_int callCount;

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * The action that the file names, shared by every machine.
 */
CS_ACTION(memoryAction) { atomic_fetch_add_explicit(&callCount, 1, memory_order_relaxed); }

/**
 * The evaluation that the file names.
 * @return 1, always true.
 */
CS_EVALUATION(memoryAlways) { return 1; }

/**
 * The evaluation of a transition that is never taken.
 * @return 0.
 */
CS_EVALUATION(memoryNever) { return 0; }

/**
 * Create a machine that is blocked in its only state.
 * @param name The name of the state.
 * @param id The ID of the state.
 * @return The machine, not started.
 */
static StateMachine* createBlocked(const char* name, int id) {
    StateMachine* sm = csCreateStateMachine(name);
    State* state = csCreateState(id);
    Transition* transition = csCreateTransition(0);

    csSetStName(state, name);
    csSetStAction(state, memoryAction);
    csSetTrInOutID(transition, CS_INITIAL, id);
    csSetEvaluation(transition, memoryAlways);
    csAddState(sm, state);
    csAddTransition(sm, transition);

    return sm;
}

/**
 * The error of a machine, text included, does not change when another machine has one: while loading, checking and running
 * (B19).
 */
static void testErrorsApart(void) {
    StateMachine* first = createBlocked("first", 1);
    StateMachine* second = createBlocked("second", 2);
    StateMachine* third = csCreateStateMachine("third");

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(first, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csCheckStateMachineIntegrity(second, false));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(first));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(second));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_READ, csLoadJSONFile(third, "/third/file.json", false));

    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, csGetError(first)->m_code);
    TEST_ASSERT_EQUAL_INT(1, csGetError(first)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("state 1 (first) is blocked: none of its transitions is possible", csGetError(first)->m_message);
    TEST_ASSERT_EQUAL_INT(2, csGetError(second)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("state 2 (second) is blocked: none of its transitions is possible", csGetError(second)->m_message);
    TEST_ASSERT_EQUAL_STRING("/third/file.json cannot be opened", csGetError(third)->m_message);

    csFreeStateMachine(&first);
    csFreeStateMachine(&second);
    csFreeStateMachine(&third);
}

/**
 * Load a file that is accepted, run it to its blocked state, and check its error.
 * @return The number of things that are wrong.
 */
static int runRightFile(void) {
    StateMachine* sm = csCreateStateMachine("right");
    int errorCount = csLoadJSONFile(sm, CS_TEST_DATA_DIR "/everything.json", false) != CS_ERR_OK;

    errorCount += csStart(sm) != CS_STATUS_ERROR;
    errorCount += csGetError(sm)->m_stateId != 5 || strstr(csGetError(sm)->m_message, "the_state_with_the_longest_name") == NULL;
    csStop(sm);
    errorCount += csStart(sm) != CS_STATUS_FINISHED;
    csFreeStateMachine(&sm);

    return errorCount;
}

/**
 * Load files that are refused, build a machine by hand, and check their errors.
 * @param id A number that no other thread has, which appears in the texts.
 * @return The number of things that are wrong.
 */
static int runWrongFiles(int id) {
    StateMachine* sm = csCreateStateMachine("wrong");
    StateMachine* blocked = NULL;
    char name[64];
    int errorCount = 0;

    errorCount += csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_1.c", false) != CS_ERR_INVALID_JSON;
    errorCount += strstr(csGetError(sm)->m_message, "test_1.c is not strict JSON, line 1, column 1: ") == NULL;
    errorCount += csLoadJSONFile(sm, CS_TEST_DATA_DIR "/test_1.json", false) != CS_ERR_MISSING_FUNCTION;
    errorCount += strstr(csGetError(sm)->m_message, "fa11 (csAction_fa11), fa12 (csAction_fa12)") == NULL;

    snprintf(name, sizeof(name), "/nothing/%d.json", id);
    errorCount += csLoadJSONFile(sm, name, false) != CS_ERR_FILE_NOT_READ;

    blocked = createBlocked(name, id);
    errorCount += csCheckStateMachineIntegrity(blocked, false) != CS_ERR_OK || csStart(blocked) != CS_STATUS_ERROR;
    errorCount += csGetError(blocked)->m_stateId != id || strstr(csGetError(blocked)->m_message, name) == NULL;
    errorCount += strstr(csGetError(sm)->m_message, name) == NULL;

    csFreeStateMachine(&blocked);
    csFreeStateMachine(&sm);

    return errorCount;
}

/**
 * Load and run machines, with nothing that synchronizes this thread with the others.
 * @param argument The worker.
 * @return NULL.
 */
static void* work(void* argument) {
    Worker* worker = (Worker*)argument;

    for (int i = 0; i < ROUND_COUNT; i++) {
        worker->m_errorCount += runRightFile();
        worker->m_errorCount += runWrongFiles(worker->m_id);
    }

    return NULL;
}

/**
 * Several threads load, check and run their own machines at the same time (B19). ThreadSanitizer tells what they share.
 */
static void testThreads(void) {
    pthread_t threads[THREAD_COUNT];
    Worker workers[THREAD_COUNT];

    for (int i = 0; i < THREAD_COUNT; i++) {
        workers[i].m_id = 1000 + i;
        workers[i].m_errorCount = 0;
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, work, &workers[i]));
    }

    for (int i = 0; i < THREAD_COUNT; i++) {
        pthread_join(threads[i], NULL);
    }

    for (int i = 0; i < THREAD_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT(0, workers[i].m_errorCount);
    }
    TEST_ASSERT_TRUE(atomic_load(&callCount) > 0);
}

/**
 * Run the tests of several machines.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testErrorsApart);
    RUN_TEST(testThreads);

    return UNITY_END();
}
