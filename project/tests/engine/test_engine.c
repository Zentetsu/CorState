/*
 * File: test_engine.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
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

#include "engine/engine.h"
#include "support/support.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;
static int answer = 0;
static int evaluation_count = 0;
static atomic_bool is_action_running;
static atomic_bool is_stop_sent;
static atomic_bool is_stopping_over;

/**
 * Create a machine and forget the calls before each test.
 */
void setUp(void) {
    sm = cs_create_state_machine("engine");
    answer = 0;
    evaluation_count = 0;
    cs_support_clear_log();
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * Action of the state 1.
 */
static void act1(void) { cs_support_add_to_log("1"); }

/**
 * Action of the state 2.
 */
static void act2(void) { cs_support_add_to_log("2"); }

/**
 * Action of the state 3.
 */
static void act3(void) { cs_support_add_to_log("3"); }

/**
 * Action of the state 4.
 */
static void act4(void) { cs_support_add_to_log("4"); }

/**
 * An action that requests a stop, as a robot that sees a problem.
 */
static void act_and_stop(void) {
    cs_support_add_to_log("stop");
    cs_stop(sm);
}

/**
 * An action that lasts until the other thread has requested a stop.
 */
static void act_until_stopped(void) {
    cs_support_add_to_log("begin");
    atomic_store(&is_action_running, true);
    while (!atomic_load(&is_stop_sent)) {
    }
    cs_support_add_to_log("end");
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
    evaluation_count++;
    return answer;
}

/**
 * Request a stop, and be true.
 * @return 1.
 */
static int stop_and_go(void) {
    cs_stop(sm);
    return 1;
}

/**
 * Check the machine, which must be accepted.
 */
static void check(void) { TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false)); }

/**
 * Build a machine with two levels: 1 -> 2 { 3 } -> 4 -> end.
 */
static void build_nested(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_state(sm, 2, CS_NO_ID, true, act2);
    cs_support_add_state(sm, 3, 2, false, act3);
    cs_support_add_state(sm, 4, CS_NO_ID, false, act4);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, 2, always);
    cs_support_add_transition(sm, 2, -2, 3, always);
    cs_support_add_transition(sm, 3, 3, -2, always);
    cs_support_add_transition(sm, 4, 2, 4, always);
    cs_support_add_transition(sm, 5, 4, CS_FINAL, always);
}

/**
 * Build the state 1 and, inside it, the states 2 then 3, one in the other, and a jump from the state 4 to the state 3.
 * @param action The action of the state 2, in the middle of the jump.
 */
static void build_jump(void (*action)(void)) {
    cs_support_add_state(sm, 4, CS_NO_ID, false, act4);
    cs_support_add_state(sm, 1, CS_NO_ID, true, act1);
    cs_support_add_state(sm, 2, 1, true, action);
    cs_support_add_state(sm, 3, 2, false, act3);
    cs_support_add_transition(sm, 0, CS_INITIAL, 4, always);
    cs_support_add_transition(sm, 1, 4, 3, always);
    cs_support_add_transition(sm, 2, 3, CS_FINAL, always);
}

/**
 * Write an event in the log.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void log_event(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    const char* names[] = {"transition", "entered", "inner", "end", "error"};
    char text[64];

    snprintf(text, sizeof(text), "%s(%d,%d)", names[event->type], event->transition_id, event->state_id);
    cs_support_add_to_log(text);
}

/**
 * Each step takes one transition and gives the status, and the exit of the inner machine is a step without action (B1,
 * B2, B7, B8).
 */
static void test_one_transition_per_step(void) {
    const char* logs[] = {"1", "1 2", "1 2 3", "1 2 3", "1 2 3 4"};

    build_nested();
    check();

    for (int i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
        TEST_ASSERT_EQUAL_STRING(logs[i], cs_support_get_log());
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("1 2 3 4", cs_support_get_log());
}

/**
 * cs_start does exactly what the steps do one by one, reports included (B2).
 */
static void test_start_equals_steps(void) {
    char steps[1024];

    build_nested();
    check();
    cs_set_report_handler(sm, log_event, NULL);

    while (cs_step(sm) == CS_STATUS_RUNNING) {
    }
    snprintf(steps, sizeof(steps), "%s", cs_support_get_log());

    cs_support_clear_log();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING(steps, cs_support_get_log());
}

/**
 * The machine reports each transition, state entered, inner machine finished, and its end (B17).
 */
static void test_events(void) {
    build_nested();
    check();
    cs_set_report_handler(sm, log_event, NULL);
    cs_start(sm);

    TEST_ASSERT_EQUAL_STRING(
        "transition(0,-1) entered(-1,1) 1 transition(1,1) entered(-1,2) 2 transition(2,2) entered(-1,3) 3 transition(3,3) inner(-1,2) transition(4,2) entered(-1,4) 4 transition(5,4) end(-1,-1)",
        cs_support_get_log());
}

/**
 * An evaluation is called once per step, and any value other than 0 is true (B5, B6).
 */
static void test_evaluation_once(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, CS_FINAL, ask);
    cs_support_add_transition(sm, 2, 1, 1, always);
    check();

    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(0, evaluation_count);
    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(1, evaluation_count);
    TEST_ASSERT_EQUAL_STRING("1 1", cs_support_get_log());

    answer = -2;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(2, evaluation_count);
}

/**
 * A blocked state is an error that gives its ID and its name, and is reported (D1).
 */
static void test_blocked(void) {
    cs_set_st_name(cs_support_add_state(sm, 1, CS_NO_ID, false, act1), "idle");
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, CS_FINAL, never);
    check();
    cs_step(sm);
    cs_set_report_handler(sm, log_event, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(1, cs_get_error(sm)->state_id);
    TEST_ASSERT_NOT_NULL(strstr(cs_get_error(sm)->message, "idle"));
    TEST_ASSERT_EQUAL_STRING("1 error(-1,1)", cs_support_get_log());
}

/**
 * A false initial transition is an error without state (D1).
 */
static void test_blocked_at_once(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, never);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_STRING("", cs_support_get_log());
}

/**
 * After the end or an error, a step calls nothing and gives the same result ("Exact order", point 6).
 */
static void test_step_after_end(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, CS_FINAL, ask);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    answer = 1;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(1, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_INT(1, evaluation_count);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(2, evaluation_count);
    TEST_ASSERT_EQUAL_STRING("1 1", cs_support_get_log());
}

/**
 * Starting again begins from the initial transition, after an end, an error, or in the middle of an inner machine (B15).
 */
static void test_start_again(void) {
    build_nested();
    check();

    for (int steps = 0; steps <= 6; steps++) {
        for (int i = 0; i < steps; i++) {
            cs_step(sm);
        }

        cs_support_clear_log();
        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
        TEST_ASSERT_EQUAL_STRING("1 2 3 4", cs_support_get_log());
        cs_restart(sm);
    }

    cs_set_evaluation((cs_transition_t*)cs_dictionary_get_by_index(sm->transitions, 5), ask);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    cs_restart(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_get_error(sm)->code);
    cs_support_clear_log();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("1", cs_support_get_log());
}

/**
 * A machine that was not checked, or that changed since, does not run.
 */
static void test_not_checked(void) {
    build_nested();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, cs_get_error(sm)->code);

    check();
    cs_step(sm);
    cs_step(sm);
    cs_remove_state(sm, 2);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NOT_CHECKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_STRING("1 2", cs_support_get_log());
}

/**
 * Interrupts are tried first, outermost state first, and leave every level inside (D2, B9).
 */
static void test_interrupts(void) {
    build_jump(act2);
    cs_set_tr_interrupt(cs_support_add_transition(sm, 3, 2, CS_FINAL, ask), true);
    cs_set_tr_interrupt(cs_support_add_transition(sm, 4, 1, 4, ask), true);
    check();
    cs_step(sm);
    cs_step(sm);
    cs_set_report_handler(sm, log_event, NULL);
    answer = 1;
    cs_step(sm);

    TEST_ASSERT_EQUAL_STRING("4 1 2 3 transition(4,3) entered(-1,4) 4", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(1, evaluation_count);
    TEST_ASSERT_EQUAL_INT(1, cs_generic_list_get_size(sm->states_stack));
}

/**
 * An interrupt X -> -X that stays true ends the inner machine once, then lets X be left (D2).
 */
static void test_interrupt_to_own_exit(void) {
    build_nested();
    cs_set_tr_interrupt(cs_support_add_transition(sm, 6, 2, -2, always), true);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1 2 4", cs_support_get_log());
}

/**
 * Jumping in enters every level crossed, outermost first, and the end is possible from inside (B11, B12).
 */
static void test_jump_in(void) {
    build_jump(act2);
    check();

    cs_step(sm);
    cs_step(sm);
    TEST_ASSERT_EQUAL_STRING("4 1 2 3", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(3, cs_generic_list_get_size(sm->states_stack));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(0, cs_generic_list_get_size(sm->states_stack));
}

/**
 * A stop requested before the start ends it at once, before the initial transition is tried, and the start after that
 * one runs normally (B16).
 */
static void test_stop_before_start(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, ask);
    cs_support_add_transition(sm, 1, 1, CS_FINAL, always);
    cs_stop(sm);
    check();
    answer = 1;
    cs_set_report_handler(sm, log_event, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(0, evaluation_count);
    TEST_ASSERT_EQUAL_STRING("end(-1,-1)", cs_support_get_log());

    cs_set_report_handler(sm, NULL, NULL);
    cs_support_clear_log();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1", cs_support_get_log());
}

/**
 * A stop requested between two steps is taken by the next one, which calls nothing, also after cs_restart (B16).
 */
static void test_stop_between_steps(void) {
    build_nested();
    check();
    cs_step(sm);
    cs_stop(sm);
    cs_restart(sm);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("1", cs_support_get_log());

    cs_restart(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", cs_support_get_log());
}

/**
 * A stop requested by an action in the middle of a jump keeps the levels below from being entered, and the step gives
 * the end (B16).
 */
static void test_stop_in_jump(void) {
    build_jump(act_and_stop);
    check();

    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("4 1 stop", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("4 1 stop", cs_support_get_log());
}

/**
 * Request a stop when a state is entered.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void stop_when_entered(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    if (event->type == CS_EVENT_STATE_ENTERED) {
        cs_stop(sm);
    }
}

/**
 * A stop requested while the entry in a state is reported comes before the action, which is not called (B16).
 */
static void test_stop_in_report(void) {
    build_nested();
    check();
    cs_set_report_handler(sm, stop_when_entered, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("", cs_support_get_log());
}

/**
 * Request a stop while the first end is reported.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void stop_at_first_end(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    if (event->type == CS_EVENT_END && evaluation_count == 0) {
        evaluation_count++;
        cs_stop(sm);
    }
}

/**
 * A stop requested while the end is reported is not lost: the machine has already ended, so it ends the next start before
 * anything is called, and the start after that one runs normally (B16).
 */
static void test_stop_in_end_report(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, CS_FINAL, always);
    check();
    cs_set_report_handler(sm, stop_at_first_end, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", cs_support_get_log());
}

/**
 * An action that tries to put the machine back at its start, in the middle of a jump.
 */
static void act_and_restart(void) {
    cs_support_add_to_log("restart");
    cs_restart(sm);
}

/**
 * cs_restart from an action, in the middle of a jump into three levels, changes nothing (B21): the jump goes on, and the next
 * step takes the transition of the state reached, not one of a machine that is half restarted.
 */
static void test_restart_in_jump(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, true, act1);
    cs_support_add_state(sm, 2, 1, true, act_and_restart);
    cs_support_add_state(sm, 3, 2, false, act3);
    cs_support_add_transition(sm, 0, CS_INITIAL, 3, always);
    cs_support_add_transition(sm, 1, -1, 2, never);
    cs_support_add_transition(sm, 2, -2, 3, never);
    cs_support_add_transition(sm, 3, 3, -1, always);
    cs_support_add_transition(sm, 4, 1, CS_FINAL, always);
    check();
    cs_set_report_handler(sm, log_event, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_STRING("transition(0,-1) entered(-1,1) 1 entered(-1,2) restart entered(-1,3) 3", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
}

/**
 * A stop requested during an evaluation, even a true one, calls neither the action nor another evaluation (B16).
 */
static void test_stop_in_evaluation(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, stop_and_go);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("", cs_support_get_log());
}

/**
 * A stop requested after an error does not change the result, and ends the next start (B16, "Exact order", point 6).
 */
static void test_stop_after_error(void) {
    cs_support_add_state(sm, 1, CS_NO_ID, false, act1);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    check();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    cs_stop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("1 1", cs_support_get_log());
}

/**
 * Wait for the action to run, then request a stop.
 * @param argument Not used.
 * @return NULL.
 */
static void* stop_from_thread(void* argument) {
    while (!atomic_load(&is_action_running)) {
    }
    cs_stop(sm);
    atomic_store(&is_stop_sent, true);

    return NULL;
}

/**
 * A stop requested by another thread while an action runs lets it finish, then nothing more is called (B16).
 */
static void test_stop_from_thread(void) {
    pthread_t thread;

    atomic_store(&is_action_running, false);
    atomic_store(&is_stop_sent, false);
    cs_support_add_state(sm, 1, CS_NO_ID, false, act_until_stopped);
    cs_support_add_state(sm, 2, CS_NO_ID, false, act2);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, 2, ask);
    cs_support_add_transition(sm, 2, 2, CS_FINAL, always);
    check();

    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, stop_from_thread, NULL));
    cs_status_t status = cs_start(sm);
    pthread_join(thread, NULL);

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, status);
    TEST_ASSERT_EQUAL_STRING("begin end", cs_support_get_log());
    TEST_ASSERT_EQUAL_INT(0, evaluation_count);
}

/**
 * An action that does nothing.
 */
static void act_nothing(void) {}

/**
 * Request stops without a pause, until told to finish. The order is relaxed on purpose: nothing but the stop request
 * itself is synchronized with the thread that runs the machine, so that ThreadSanitizer can see a race.
 * @param argument Not used.
 * @return NULL.
 */
static void* stop_without_pause(void* argument) {
    while (!atomic_load_explicit(&is_stopping_over, memory_order_relaxed)) {
        cs_stop(sm);
    }

    return NULL;
}

/**
 * Stops requested by another thread at any point of the steps, the ends and the starts always end an endless machine, and
 * disturb nothing else (B16).
 */
static void test_stops_at_any_time(void) {
    pthread_t thread;
    int finished_count = 0;

    cs_support_add_state(sm, 1, CS_NO_ID, true, act_nothing);
    cs_support_add_state(sm, 2, 1, false, act_nothing);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, -1, 2, always);
    cs_support_add_transition(sm, 2, 2, 2, always);
    cs_support_add_transition(sm, 3, 1, CS_FINAL, always);
    check();

    atomic_store(&is_stopping_over, false);
    TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, stop_without_pause, NULL));
    for (int i = 0; i < 1000; i++) {
        finished_count += cs_start(sm) == CS_STATUS_FINISHED && cs_get_error(sm)->code == CS_ERR_OK;
    }
    atomic_store_explicit(&is_stopping_over, true, memory_order_relaxed);
    pthread_join(thread, NULL);

    TEST_ASSERT_EQUAL_INT(1000, finished_count);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_one_transition_per_step);
    RUN_TEST(test_start_equals_steps);
    RUN_TEST(test_events);
    RUN_TEST(test_evaluation_once);
    RUN_TEST(test_blocked);
    RUN_TEST(test_blocked_at_once);
    RUN_TEST(test_step_after_end);
    RUN_TEST(test_start_again);
    RUN_TEST(test_not_checked);
    RUN_TEST(test_interrupts);
    RUN_TEST(test_interrupt_to_own_exit);
    RUN_TEST(test_jump_in);
    RUN_TEST(test_stop_before_start);
    RUN_TEST(test_stop_between_steps);
    RUN_TEST(test_stop_in_jump);
    RUN_TEST(test_stop_in_report);
    RUN_TEST(test_stop_in_end_report);
    RUN_TEST(test_restart_in_jump);
    RUN_TEST(test_stop_in_evaluation);
    RUN_TEST(test_stop_after_error);
    RUN_TEST(test_stop_from_thread);
    RUN_TEST(test_stops_at_any_time);

    return UNITY_END();
}
