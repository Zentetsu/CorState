/*
 * File: test_machines.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "corstate/corstate.h"
#include "unity.h"

#define THREAD_COUNT 8
#define ROUND_COUNT 50

/* What a thread does, and what it found. */
typedef struct {
    int id;
    int error_count;
} worker_t;

static atomic_int call_count;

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
CS_ACTION(memoryAction) { atomic_fetch_add_explicit(&call_count, 1, memory_order_relaxed); }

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
static cs_state_machine_t* create_blocked(const char* name, int id) {
    cs_state_machine_t* sm = cs_create_state_machine(name);
    cs_state_t* state = cs_create_state(id);
    cs_transition_t* transition = cs_create_transition(0);

    cs_set_st_name(state, name);
    cs_set_st_action(state, memoryAction);
    cs_set_tr_in_out_id(transition, CS_INITIAL, id);
    cs_set_evaluation(transition, memoryAlways);
    cs_add_state(sm, state);
    cs_add_transition(sm, transition);

    return sm;
}

/**
 * The error of a machine, text included, does not change when another machine has one: while loading, checking and running
 * (B19).
 */
static void test_errors_apart(void) {
    cs_state_machine_t* first = create_blocked("first", 1);
    cs_state_machine_t* second = create_blocked("second", 2);
    cs_state_machine_t* third = cs_create_state_machine("third");

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(first, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(second, false));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(first));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(second));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_READ, cs_load_json_file(third, "/third/file.json", false));

    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, cs_get_error(first)->code);
    TEST_ASSERT_EQUAL_INT(1, cs_get_error(first)->state_id);
    TEST_ASSERT_EQUAL_STRING("state 1 (first) is blocked: none of its transitions is possible", cs_get_error(first)->message);
    TEST_ASSERT_EQUAL_INT(2, cs_get_error(second)->state_id);
    TEST_ASSERT_EQUAL_STRING("state 2 (second) is blocked: none of its transitions is possible", cs_get_error(second)->message);
    TEST_ASSERT_EQUAL_STRING("/third/file.json cannot be opened", cs_get_error(third)->message);

    cs_free_state_machine(&first);
    cs_free_state_machine(&second);
    cs_free_state_machine(&third);
}

/**
 * Load a file that is accepted, run it to its blocked state, and check its error.
 * @return The number of things that are wrong.
 */
static int run_right_file(void) {
    cs_state_machine_t* sm = cs_create_state_machine("right");
    int error_count = cs_load_json_file(sm, CS_TEST_DATA_DIR "/everything.json", false) != CS_ERR_OK;

    error_count += cs_start(sm) != CS_STATUS_ERROR;
    error_count += cs_get_error(sm)->state_id != 5 || strstr(cs_get_error(sm)->message, "the_state_with_the_longest_name") == NULL;
    cs_stop(sm);
    error_count += cs_start(sm) != CS_STATUS_FINISHED;
    cs_free_state_machine(&sm);

    return error_count;
}

/**
 * Load files that are refused, build a machine by hand, and check their errors.
 * @param id A number that no other thread has, which appears in the texts.
 * @return The number of things that are wrong.
 */
static int run_wrong_files(int id) {
    cs_state_machine_t* sm = cs_create_state_machine("wrong");
    cs_state_machine_t* blocked = NULL;
    char name[64];
    int error_count = 0;

    error_count += cs_load_json_file(sm, CS_TEST_DATA_DIR "/test_1.c", false) != CS_ERR_INVALID_JSON;
    error_count += strstr(cs_get_error(sm)->message, "test_1.c is not strict JSON, line 1, column 1: ") == NULL;
    error_count += cs_load_json_file(sm, CS_TEST_DATA_DIR "/test_1.json", false) != CS_ERR_MISSING_FUNCTION;
    error_count += strstr(cs_get_error(sm)->message, "fa11 (cs_action_fa11), fa12 (cs_action_fa12)") == NULL;

    snprintf(name, sizeof(name), "/nothing/%d.json", id);
    error_count += cs_load_json_file(sm, name, false) != CS_ERR_FILE_NOT_READ;

    blocked = create_blocked(name, id);
    error_count += cs_check_state_machine_integrity(blocked, false) != CS_ERR_OK || cs_start(blocked) != CS_STATUS_ERROR;
    error_count += cs_get_error(blocked)->state_id != id || strstr(cs_get_error(blocked)->message, name) == NULL;
    error_count += strstr(cs_get_error(sm)->message, name) == NULL;

    cs_free_state_machine(&blocked);
    cs_free_state_machine(&sm);

    return error_count;
}

/**
 * Load and run machines, with nothing that synchronizes this thread with the others.
 * @param argument The worker.
 * @return NULL.
 */
static void* work(void* argument) {
    worker_t* worker = (worker_t*)argument;

    for (int i = 0; i < ROUND_COUNT; i++) {
        worker->error_count += run_right_file();
        worker->error_count += run_wrong_files(worker->id);
    }

    return NULL;
}

/**
 * Several threads load, check and run their own machines at the same time (B19). ThreadSanitizer tells what they share.
 */
static void test_threads(void) {
    pthread_t threads[THREAD_COUNT];
    worker_t workers[THREAD_COUNT];

    for (int i = 0; i < THREAD_COUNT; i++) {
        workers[i].id = 1000 + i;
        workers[i].error_count = 0;
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[i], NULL, work, &workers[i]));
    }

    for (int i = 0; i < THREAD_COUNT; i++) {
        pthread_join(threads[i], NULL);
    }

    for (int i = 0; i < THREAD_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT(0, workers[i].error_count);
    }
    TEST_ASSERT_TRUE(atomic_load(&call_count) > 0);
}

/**
 * Run the tests of several machines.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_errors_apart);
    RUN_TEST(test_threads);

    return UNITY_END();
}
