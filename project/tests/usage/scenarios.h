/*
 * File: scenarios.h
 * Created Date: Tuesday, December 22nd 2026, 4:12:45 pm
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

#ifndef CS_SCENARIOS_H
#define CS_SCENARIOS_H

/* What a program does with the library, from one end to the other, with the public header only. This file is compiled as C
 * by test_usage_c.c and as C++ by test_usage_cpp.cpp, so both languages do exactly the same thing. It contains no cast:
 * neither language needs one. Each program first includes its own declarations of the functions of the robot. */

#include <stdio.h>
#include <string.h>

#include "corstate/corstate.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;
static cs_event_t events[16];
static int event_count = 0;

/* A function that is refused from inside a step, called with what it needs. */
typedef struct {
    const char* name;
    int (*call)(void);
    int expected; /* the answer of call when the function did nothing */
} cs_nested_call_t;

/* Where the program is when it makes the nested call. */
enum { IN_ACTION, IN_EVALUATION, IN_REPORT, PLACE_COUNT };

static const cs_nested_call_t* nested_call = NULL;
static int nested_place = IN_ACTION;
static int nested_count = 0;
static int nested_wrong_count = 0;
static cs_state_machine_t* other = NULL;

/* The programs in C and in C++ run at the same time: each has its own file. */
#ifdef __cplusplus
#define TRACE_PATH CS_TEST_OUTPUT_DIR "/usage_cpp.trace.jsonl"
#else
#define TRACE_PATH CS_TEST_OUTPUT_DIR "/usage_c.trace.jsonl"
#endif

/**
 * Create a machine and forget the calls and the reports before each test.
 */
void setUp(void) {
    sm = cs_create_state_machine("robot");
    event_count = 0;
    nested_call = NULL;
    nested_count = 0;
    nested_wrong_count = 0;
    reset_robot();
}

/**
 * Free the machine after each test.
 */
void tearDown(void) {
    cs_free_state_machine(&sm);
    TEST_ASSERT_TRUE(sm == NULL);
}

/**
 * Keep a report.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data The address of the events, as given with the handler.
 */
static void keep_event(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    TEST_ASSERT_TRUE(machine == sm);
    TEST_ASSERT_TRUE(user_data == events);
    TEST_ASSERT_TRUE(event_count < 16);
    events[event_count] = *event;
    event_count++;
}

/**
 * An action that requests a stop.
 */
static void stop_robot(void) { cs_stop(sm); }

/**
 * Give an evaluation that is always true, that a file could not name.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * Check a report.
 * @param index The position of the report.
 * @param type The type expected.
 * @param transition_id The transition expected, or CS_NO_ID.
 * @param state_id The state expected, or CS_NO_ID.
 */
static void assert_event(int index, cs_event_type_t type, int transition_id, int state_id) {
    TEST_ASSERT_TRUE(index < event_count);
    TEST_ASSERT_EQUAL_INT(type, events[index].type);
    TEST_ASSERT_EQUAL_INT(transition_id, events[index].transition_id);
    TEST_ASSERT_EQUAL_INT(state_id, events[index].state_id);
}

/**
 * Load a machine whose functions are found by their names in this program.
 */
static void load_robot(void) { TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/robot.json", true), cs_get_error(sm)->message); }

/**
 * Add a state to the machine.
 * @param id The ID of the state.
 * @param name Its name.
 * @param action Its action.
 * @return The state, which belongs to the machine.
 */
static cs_state_t* add_robot_state(int id, const char* name, void (*action)(void)) {
    cs_state_t* state = cs_create_state(id);

    cs_set_st_name(state, name);
    cs_set_st_action(state, action);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_state(sm, state));
    TEST_ASSERT_EQUAL_INT(id, cs_get_st_id(state));

    return state;
}

/**
 * Add a transition to the machine.
 * @param id The ID of the transition.
 * @param id_in The state it starts at.
 * @param id_out The state it goes to.
 * @param evaluation Its evaluation.
 * @return The transition, which belongs to the machine.
 */
static cs_transition_t* add_robot_transition(int id, int id_in, int id_out, int (*evaluation)(void)) {
    cs_transition_t* transition = cs_create_transition(id);
    int start = 0;
    int finish = 0;

    cs_set_tr_in_out_id(transition, id_in, id_out);
    cs_set_evaluation(transition, evaluation);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_add_transition(sm, transition));

    cs_get_tr_in_out_id(transition, &start, &finish);
    TEST_ASSERT_EQUAL_INT(id, cs_get_tr_id(transition));
    TEST_ASSERT_EQUAL_INT(id_in, start);
    TEST_ASSERT_EQUAL_INT(id_out, finish);

    return transition;
}

/**
 * Build by hand the machine read -> work { move } -> end, which an interrupt ends as soon as work is entered.
 * @param inner The action of work and of move.
 */
static void build_robot(void (*inner)(void)) {
    add_robot_state(1, "read", readConfig);
    cs_state_t* work = add_robot_state(2, "work", inner);
    cs_state_t* move = add_robot_state(3, "move", inner);

    cs_set_st_encapsulated_module(work, true);
    cs_set_st_parent(move, cs_get_st_id(work));
    TEST_ASSERT_TRUE(cs_get_st_encapsulated_module(work));

    add_robot_transition(0, CS_INITIAL, 1, in);
    add_robot_transition(1, 1, 2, validConfig);
    add_robot_transition(2, -2, 3, always);
    add_robot_transition(3, 3, -2, always);
    cs_set_tr_interrupt(add_robot_transition(4, 2, 1, always), false);
    cs_set_tr_interrupt(add_robot_transition(5, 2, CS_FINAL, always), true);
}

/**
 * A machine is built by hand, checked, started, and started again (B15).
 */
static void test_build_by_hand(void) {
    build_robot(moveRobot);
    TEST_ASSERT_EQUAL_STRING("robot", cs_get_name(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());

    reset_robot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
}

/**
 * A change after the check needs a new one, and a state removed is missed by the transitions that name it (B14).
 */
static void test_change_by_hand(void) {
    build_robot(moveRobot);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));

    cs_remove_state(sm, 3);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NOT_CHECKED, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_UNKNOWN_STATE, cs_check_state_machine_integrity(sm, false));

    cs_remove_transition(sm, 2);
    cs_remove_transition(sm, 3);
    cs_remove_transition(sm, 4);
    cs_remove_transition(sm, 5);
    cs_remove_transition(sm, 1);
    cs_remove_state(sm, 2);
    add_robot_transition(6, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());
}

/**
 * A file is loaded, its functions are found by their names, and the program makes the steps itself (B2).
 */
static void test_load_and_step(void) {
    load_robot();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
}

/**
 * The names that are not found are listed, and the machine is left empty: it can load another file (B13).
 */
static void test_missing_function(void) {
    TEST_ASSERT_EQUAL_INT(CS_ERR_MISSING_FUNCTION, cs_load_json_file(sm, CS_TEST_DATA_DIR "/robot_old.json", false));
    TEST_ASSERT_TRUE(strstr(cs_get_error(sm)->message, "not found: forgottenMacro (cs_action_forgottenMacro); ") != NULL);

    load_robot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
}

/**
 * The error of a blocked machine gives the code, the ID and the name of the state, until the next start (D1).
 */
static void test_error_detail(void) {
    load_robot();
    set_config_valid(0);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));

    const cs_error_detail_t* error = cs_get_error(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, error->code);
    TEST_ASSERT_EQUAL_INT(1, error->state_id);
    TEST_ASSERT_TRUE(strstr(error->message, "read") != NULL);

    cs_restart(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
    TEST_ASSERT_EQUAL_STRING("", cs_get_error(sm)->message);
}

/**
 * The report handler receives each event with its user data (B17), and the error of a blocked state too.
 */
static void test_report_handler(void) {
    load_robot();
    cs_set_report_handler(sm, keep_event, events);
    cs_start(sm);

    TEST_ASSERT_EQUAL_INT(6, event_count);
    assert_event(0, CS_EVENT_TRANSITION, 0, CS_NO_ID);
    assert_event(1, CS_EVENT_STATE_ENTERED, CS_NO_ID, 1);
    assert_event(2, CS_EVENT_TRANSITION, 1, 1);
    assert_event(3, CS_EVENT_STATE_ENTERED, CS_NO_ID, 2);
    assert_event(4, CS_EVENT_TRANSITION, 2, 2);
    assert_event(5, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    event_count = 0;
    set_config_valid(0);
    cs_start(sm);
    TEST_ASSERT_EQUAL_INT(3, event_count);
    assert_event(2, CS_EVENT_ERROR, CS_NO_ID, 1);
}

/**
 * A stop is taken by the next step, or by the next start, and the start after that one runs normally (B16).
 */
static void test_stop_from_outside(void) {
    load_robot();
    cs_step(sm);
    cs_stop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());

    cs_stop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());

    reset_robot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
}

/**
 * A stop requested by an action ends the machine in the same step (B16).
 */
static void test_stop_from_action(void) {
    build_robot(stop_robot);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, cs_step(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());
}

/**
 * Call cs_step.
 * @return Its result.
 */
static int call_step(void) { return cs_step(sm); }

/**
 * Call cs_start.
 * @return Its result.
 */
static int call_start(void) { return cs_start(sm); }

/**
 * Call cs_restart.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int call_restart(void) {
    cs_restart(sm);

    return CS_ERR_OK;
}

/**
 * Call cs_add_state, with a state that still belongs to the caller after a refusal.
 * @return Its result.
 */
static int call_add_state(void) {
    cs_state_t* state = cs_create_state(7);
    int error = cs_add_state(sm, state);

    cs_free_state(&state);

    return error;
}

/**
 * Call cs_remove_state, with the state that is active or about to be.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int call_remove_state(void) {
    cs_remove_state(sm, 1);

    return CS_ERR_OK;
}

/**
 * Call cs_add_transition, with a transition that still belongs to the caller after a refusal.
 * @return Its result.
 */
static int call_add_transition(void) {
    cs_transition_t* transition = cs_create_transition(7);
    int error = cs_add_transition(sm, transition);

    cs_free_transition(&transition);

    return error;
}

/**
 * Call cs_remove_transition, with the initial transition.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int call_remove_transition(void) {
    cs_remove_transition(sm, 0);

    return CS_ERR_OK;
}

/**
 * Call cs_load_json_file, with a file that is accepted.
 * @return Its result.
 */
static int call_load(void) { return cs_load_json_file(sm, CS_TEST_DATA_DIR "/robot.json", true); }

/**
 * Call cs_check_state_machine_integrity.
 * @return Its result.
 */
static int call_check(void) { return cs_check_state_machine_integrity(sm, true); }

/**
 * Call cs_free_state_machine.
 * @return 1 when the pointer is kept, 0 when it is set to NULL.
 */
static int call_free(void) {
    cs_state_machine_t* machine = sm;
    cs_free_state_machine(&machine);

    return machine == sm;
}

/**
 * Call cs_start_trace.
 * @return Its result.
 */
static int call_start_trace(void) { return cs_start_trace(sm, 100, true); }

/**
 * Call cs_stop_trace.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int call_stop_trace(void) {
    cs_stop_trace(sm);

    return CS_ERR_OK;
}

static const cs_nested_call_t nested_calls[] = {
    {"cs_step", call_step, CS_STATUS_ERROR},
    {"cs_start", call_start, CS_STATUS_ERROR},
    {"cs_restart", call_restart, CS_ERR_OK},
    {"cs_add_state", call_add_state, CS_ERR_NESTED_CALL},
    {"cs_remove_state", call_remove_state, CS_ERR_OK},
    {"cs_add_transition", call_add_transition, CS_ERR_NESTED_CALL},
    {"cs_remove_transition", call_remove_transition, CS_ERR_OK},
    {"cs_load_json_file", call_load, CS_ERR_NESTED_CALL},
    {"cs_check_state_machine_integrity", call_check, CS_ERR_NESTED_CALL},
    {"cs_start_trace", call_start_trace, CS_ERR_NESTED_CALL},
    {"cs_stop_trace", call_stop_trace, CS_ERR_OK},
    {"cs_free_state_machine", call_free, 1},
};

/**
 * Make the nested call, if it is to be made here. Nothing is asserted: an assertion that fails would leave the step.
 * @param place Where the program is.
 */
static void call_from(int place) {
    if (nested_call != NULL && place == nested_place) {
        nested_wrong_count += nested_call->call() != nested_call->expected;
        nested_count++;
    }
}

/**
 * An action that makes the nested call.
 */
static void nest_in_action(void) {
    readConfig();
    call_from(IN_ACTION);
}

/**
 * An evaluation that makes the nested call.
 * @return 1, always true.
 */
static int nest_in_evaluation(void) {
    call_from(IN_EVALUATION);

    return 1;
}

/**
 * A report handler that makes the nested call for each event.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void nest_in_report(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    event_count++;
    call_from(IN_REPORT);
}

/**
 * Build a machine with one state, that can make the nested call from its three kinds of functions.
 * @param last The evaluation of the final transition.
 */
static void build_nesting(int (*last)(void)) {
    add_robot_state(1, "read", nest_in_action);
    add_robot_transition(0, CS_INITIAL, 1, nest_in_evaluation);
    add_robot_transition(1, 1, CS_FINAL, last);
    cs_set_report_handler(sm, nest_in_report, NULL);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
}

/**
 * Every function that would disturb a step is refused from an action, an evaluation and the report handler. The same
 * machine is used for all of them: it goes on, and starts again, as if they had not been called.
 */
static void test_nested_calls(void) {
    build_nesting(nest_in_evaluation);

    for (int place = IN_ACTION; place < PLACE_COUNT; place++) {
        for (size_t i = 0; i < sizeof(nested_calls) / sizeof(nested_calls[0]); i++) {
            nested_call = &nested_calls[i];
            nested_place = place;
            nested_count = 0;
            event_count = 0;
            reset_robot();
            cs_restart(sm);
            TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);

            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_STATUS_RUNNING, cs_step(sm), nested_call->name);
            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_NESTED_CALL, cs_get_error(sm)->code, nested_call->name);
            TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(sm)->state_id);
            TEST_ASSERT_TRUE(strstr(cs_get_error(sm)->message, nested_call->name) == cs_get_error(sm)->message);
            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_STATUS_FINISHED, cs_step(sm), nested_call->name);
            TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, cs_get_error(sm)->code);

            TEST_ASSERT_EQUAL_STRING("read", get_robot_log());
            TEST_ASSERT_EQUAL_INT(4, event_count);
            TEST_ASSERT_EQUAL_INT(place == IN_ACTION ? 1 : place == IN_EVALUATION ? 2 : 4, nested_count);
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, nested_wrong_count, nested_call->name);
        }
    }

    nested_call = NULL;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
}

/**
 * The error of the step itself is the one that cs_get_error gives, whether the nested call comes before it or is made
 * while it is reported (D1).
 */
static void test_nested_call_and_error(void) {
    build_nesting(validConfig);
    set_config_valid(0);

    for (size_t i = 0; i < sizeof(nested_calls) / sizeof(nested_calls[0]); i++) {
        nested_call = &nested_calls[i];
        nested_place = IN_REPORT;
        TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
        TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_BLOCKED, cs_get_error(sm)->code, nested_call->name);
        TEST_ASSERT_EQUAL_INT(1, cs_get_error(sm)->state_id);
        TEST_ASSERT_TRUE(strstr(cs_get_error(sm)->message, "read") != NULL);
        TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(sm));
    }

    TEST_ASSERT_EQUAL_INT(0, nested_wrong_count);
}

/**
 * Run the other machine to its end.
 * @return Its result.
 */
static int start_other(void) { return cs_start(other); }

/**
 * Make one step of the other machine.
 * @return Its result.
 */
static int step_other(void) { return cs_step(other); }

/**
 * An action of the other machine, which tries to step the one that is stepping it.
 */
static void step_back(void) {
    moveRobot();
    nested_wrong_count += cs_step(sm) != CS_STATUS_ERROR;
}

/**
 * An action of a machine may run another one, whole or step by step. The steps of the first one are still protected
 * from the functions of the other.
 */
static void test_machine_in_machine(void) {
    const cs_nested_call_t start = {"cs_start", start_other, CS_STATUS_FINISHED};
    const cs_nested_call_t step = {"cs_step", step_other, CS_STATUS_RUNNING};
    cs_state_machine_t* first = sm;

    other = cs_create_state_machine("other");
    sm = other;
    add_robot_state(1, "back", step_back);
    add_robot_transition(0, CS_INITIAL, 1, always);
    add_robot_transition(1, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    sm = first;
    build_nesting(always);

    nested_call = &start;
    nested_place = IN_ACTION;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(other)->code);

    reset_robot();
    cs_restart(other);
    nested_call = &step;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read move", get_robot_log());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(other));

    TEST_ASSERT_EQUAL_INT(0, nested_wrong_count);
    cs_free_state_machine(&other);
}

/**
 * What stays allowed from inside a step: reading the machine, changing the report handler, and a stop request.
 * @return 0 when each function gives what is expected.
 */
static int call_allowed(void) {
    int wrong_count = strcmp(cs_get_name(sm), "robot") != 0;

    wrong_count += cs_get_error(sm)->code != CS_ERR_OK;
    cs_set_report_handler(sm, NULL, NULL);
    cs_stop(sm);

    return wrong_count;
}

/**
 * The functions that do not disturb a step do their work from inside it (B16, B17).
 */
static void test_allowed_inside(void) {
    const cs_nested_call_t allowed = {"allowed", call_allowed, 0};

    build_nesting(always);

    for (int place = IN_ACTION; place < PLACE_COUNT; place++) {
        cs_set_report_handler(sm, nest_in_report, NULL);
        nested_call = &allowed;
        nested_place = place;
        nested_count = 0;
        event_count = 0;
        cs_restart(sm);

        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
        TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
        TEST_ASSERT_EQUAL_INT(1, nested_count);
        TEST_ASSERT_EQUAL_INT(place == IN_ACTION ? 2 : place == IN_EVALUATION ? 0 : 1, event_count);
    }

    TEST_ASSERT_EQUAL_INT(0, nested_wrong_count);
}

/**
 * Save the trace.
 * @return The error code.
 */
static int save_trace(void) { return cs_save_trace(sm, TRACE_PATH); }

/**
 * Read the trace that was saved.
 * @param text Receives the content of the file.
 * @param size The size of the text.
 */
static void read_trace(char* text, size_t size) {
    FILE* file = fopen(TRACE_PATH, "r");
    TEST_ASSERT_TRUE(file != NULL);
    text[fread(text, 1, size - 1, file)] = '\0';
    fclose(file);
}

/**
 * A run is recorded, saved, and what is saved is the file that the designer reads: the machine, then a line for each step. A change
 * from inside a step is refused, a save is not (T7, T12).
 */
static void test_trace(void) {
    const cs_nested_call_t saving = {"cs_save_trace", save_trace, CS_ERR_OK};
    const cs_nested_call_t stopping = {"cs_stop_trace", call_stop_trace, CS_ERR_OK};
    char text[2048];

    build_nesting(always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_NO_TRACE, cs_save_trace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_start_trace(sm, 100, true));
    nested_call = &saving;
    nested_place = IN_ACTION;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_get_error(sm)->code);
    read_trace(text, sizeof(text));
    TEST_ASSERT_TRUE(strstr(text, "\"states\": [{\"id\": 1}]") != NULL);
    TEST_ASSERT_TRUE(strstr(text, "\"events\"") == NULL);

    nested_call = &stopping;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_save_trace(sm, TRACE_PATH));
    read_trace(text, sizeof(text));
    TEST_ASSERT_TRUE(strstr(text, "\"events\": [{\"start\": true}, {\"transition\": 0}, {\"enter\": 1}]") != NULL);
    TEST_ASSERT_TRUE(strstr(text, "\"events\": [{\"transition\": 1}, {\"end\": true}]") != NULL);
    TEST_ASSERT_EQUAL_INT(0, nested_wrong_count);
    TEST_ASSERT_EQUAL_INT(2, nested_count);

    nested_call = NULL;
    cs_stop_trace(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_NO_TRACE, cs_save_trace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(0, remove(TRACE_PATH));
}

/**
 * Only the symbols count (B13): functions written without the macros are found too, when they have the same symbols.
 */
static void test_written_by_hand(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/robot_hand.json", true), cs_get_error(sm)->message);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("hand", get_robot_log());
}

/**
 * Every function accepts NULL for what must be given: it does nothing, and tells it when it returns something.
 */
static void test_null(void) {
    cs_state_machine_t* no_machine = NULL;
    cs_state_t* no_state = NULL;
    cs_transition_t* no_transition = NULL;
    cs_state_t* state = cs_create_state(1);
    cs_transition_t* transition = cs_create_transition(1);
    int start = 5;
    int finish = 6;

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_load_json_file(NULL, CS_TEST_DATA_DIR "/robot.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_load_json_file(sm, NULL, false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_check_state_machine_integrity(NULL, false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_state(NULL, state));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_state(sm, NULL));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_transition(NULL, transition));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_add_transition(sm, NULL));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_step(NULL));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(NULL));

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_get_error(NULL)->code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_error(NULL)->state_id);
    TEST_ASSERT_TRUE(strlen(cs_get_error(NULL)->message) > 0);
    TEST_ASSERT_EQUAL_STRING("", cs_get_name(NULL));
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_st_id(NULL));
    TEST_ASSERT_EQUAL_INT(0, cs_get_st_encapsulated_module(NULL));
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, cs_get_tr_id(NULL));
    cs_get_tr_in_out_id(NULL, &start, &finish);
    TEST_ASSERT_EQUAL_INT(5, start);
    TEST_ASSERT_EQUAL_INT(6, finish);
    cs_get_tr_in_out_id(transition, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_start_trace(NULL, 10, true));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_save_trace(NULL, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, cs_save_trace(sm, NULL));

    cs_stop_trace(NULL);
    cs_restart(NULL);
    cs_stop(NULL);
    cs_set_report_handler(NULL, NULL, NULL);
    cs_remove_state(NULL, 1);
    cs_remove_transition(NULL, 1);
    cs_set_st_name(NULL, "name");
    cs_set_st_action(NULL, NULL);
    cs_set_st_encapsulated_module(NULL, 1);
    cs_set_st_parent(NULL, 1);
    cs_set_tr_in_out_id(NULL, 1, 2);
    cs_set_tr_interrupt(NULL, true);
    cs_set_evaluation(NULL, NULL);

    cs_free_state_machine(NULL);
    cs_free_state_machine(&no_machine);
    cs_free_state(NULL);
    cs_free_state(&no_state);
    cs_free_transition(NULL);
    cs_free_transition(&no_transition);
    cs_free_state(&state);
    cs_free_transition(&transition);
    TEST_ASSERT_TRUE(state == NULL);
    TEST_ASSERT_TRUE(transition == NULL);

    no_machine = cs_create_state_machine(NULL);
    TEST_ASSERT_EQUAL_STRING("", cs_get_name(no_machine));
    cs_free_state_machine(&no_machine);
}

/**
 * Run the scenarios.
 */
static void run_scenarios(void) {
    RUN_TEST(test_build_by_hand);
    RUN_TEST(test_change_by_hand);
    RUN_TEST(test_load_and_step);
    RUN_TEST(test_written_by_hand);
    RUN_TEST(test_missing_function);
    RUN_TEST(test_error_detail);
    RUN_TEST(test_report_handler);
    RUN_TEST(test_stop_from_outside);
    RUN_TEST(test_stop_from_action);
    RUN_TEST(test_nested_calls);
    RUN_TEST(test_nested_call_and_error);
    RUN_TEST(test_machine_in_machine);
    RUN_TEST(test_allowed_inside);
    RUN_TEST(test_trace);
    RUN_TEST(test_null);
}

#endif /* CS_SCENARIOS_H */
