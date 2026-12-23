/*
 * File: scenarios.h
 * Created Date: Tuesday, December 22nd 2026, 4:12:45 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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

#ifndef SCENARIOS_H
#define SCENARIOS_H

/* What a program does with the library, from one end to the other, with the public header only. This file is compiled as C
 * by test_usage_c.c and as C++ by test_usage_cpp.cpp, so both languages do exactly the same thing. It contains no cast:
 * neither language needs one. Each program first includes its own declarations of the functions of the robot. */

#include <stdio.h>
#include <string.h>

#include "corstate/corstate.h"
#include "unity.h"

static StateMachine* sm = NULL;
static CsEvent events[16];
static int eventCount = 0;

/* A function that is refused from inside a step, called with what it needs. */
typedef struct NestedCall {
    const char* m_name;
    int (*m_call)(void);
    int m_expected; /* the answer of m_call when the function did nothing */
} NestedCall;

/* Where the program is when it makes the nested call. */
enum { IN_ACTION, IN_EVALUATION, IN_REPORT, PLACE_COUNT };

static const NestedCall* nestedCall = NULL;
static int nestedPlace = IN_ACTION;
static int nestedCount = 0;
static int nestedWrongCount = 0;
static StateMachine* other = NULL;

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
    sm = csCreateStateMachine("robot");
    eventCount = 0;
    nestedCall = NULL;
    nestedCount = 0;
    nestedWrongCount = 0;
    resetRobot();
}

/**
 * Free the machine after each test.
 */
void tearDown(void) {
    csFreeStateMachine(&sm);
    TEST_ASSERT_TRUE(sm == NULL);
}

/**
 * Keep a report.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData The address of the events, as given with the handler.
 */
static void keepEvent(const StateMachine* machine, const CsEvent* event, void* userData) {
    TEST_ASSERT_TRUE(machine == sm);
    TEST_ASSERT_TRUE(userData == events);
    TEST_ASSERT_TRUE(eventCount < 16);
    events[eventCount] = *event;
    eventCount++;
}

/**
 * An action that requests a stop.
 */
static void stopRobot(void) { csStop(sm); }

/**
 * Give an evaluation that is always true, that a file could not name.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * Check a report.
 * @param index The position of the report.
 * @param type The type expected.
 * @param transitionId The transition expected, or CS_NO_ID.
 * @param stateId The state expected, or CS_NO_ID.
 */
static void assertEvent(int index, CsEventType type, int transitionId, int stateId) {
    TEST_ASSERT_TRUE(index < eventCount);
    TEST_ASSERT_EQUAL_INT(type, events[index].m_type);
    TEST_ASSERT_EQUAL_INT(transitionId, events[index].m_transitionId);
    TEST_ASSERT_EQUAL_INT(stateId, events[index].m_stateId);
}

/**
 * Load a machine whose functions are found by their names in this program.
 */
static void loadRobot(void) { TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot.json", true), csGetError(sm)->m_message); }

/**
 * Add a state to the machine.
 * @param id The ID of the state.
 * @param name Its name.
 * @param action Its action.
 * @return The state, which belongs to the machine.
 */
static State* addRobotState(int id, const char* name, void (*action)(void)) {
    State* state = csCreateState(id);

    csSetStName(state, name);
    csSetStAction(state, action);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddState(sm, state));
    TEST_ASSERT_EQUAL_INT(id, csGetStID(state));

    return state;
}

/**
 * Add a transition to the machine.
 * @param id The ID of the transition.
 * @param idIn The state it starts at.
 * @param idOut The state it goes to.
 * @param evaluation Its evaluation.
 * @return The transition, which belongs to the machine.
 */
static Transition* addRobotTransition(int id, int idIn, int idOut, int (*evaluation)(void)) {
    Transition* transition = csCreateTransition(id);
    int start = 0;
    int finish = 0;

    csSetTrInOutID(transition, idIn, idOut);
    csSetEvaluation(transition, evaluation);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csAddTransition(sm, transition));

    csGetTrInOutID(transition, &start, &finish);
    TEST_ASSERT_EQUAL_INT(id, csGetTrID(transition));
    TEST_ASSERT_EQUAL_INT(idIn, start);
    TEST_ASSERT_EQUAL_INT(idOut, finish);

    return transition;
}

/**
 * Build by hand the machine read -> work { move } -> end, which an interrupt ends as soon as work is entered.
 * @param inner The action of work and of move.
 */
static void buildRobot(void (*inner)(void)) {
    addRobotState(1, "read", readConfig);
    State* work = addRobotState(2, "work", inner);
    State* move = addRobotState(3, "move", inner);

    csSetStEncapsulatedModule(work, true);
    csSetStParent(move, csGetStID(work));
    TEST_ASSERT_TRUE(csGetStEncapsulatedModule(work));

    addRobotTransition(0, CS_INITIAL, 1, in);
    addRobotTransition(1, 1, 2, validConfig);
    addRobotTransition(2, -2, 3, always);
    addRobotTransition(3, 3, -2, always);
    csSetTrInterrupt(addRobotTransition(4, 2, 1, always), false);
    csSetTrInterrupt(addRobotTransition(5, 2, CS_FINAL, always), true);
}

/**
 * A machine is built by hand, checked, started, and started again (B15).
 */
static void testBuildByHand(void) {
    buildRobot(moveRobot);
    TEST_ASSERT_EQUAL_STRING("robot", csGetName(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));

    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());

    resetRobot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
}

/**
 * A change after the check needs a new one, and a state removed is missed by the transitions that name it (B14).
 */
static void testChangeByHand(void) {
    buildRobot(moveRobot);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));

    csRemoveState(sm, 3);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NOT_CHECKED, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_UNKNOWN_STATE, csCheckStateMachineIntegrity(sm, false));

    csRemoveTransition(sm, 2);
    csRemoveTransition(sm, 3);
    csRemoveTransition(sm, 4);
    csRemoveTransition(sm, 5);
    csRemoveTransition(sm, 1);
    csRemoveState(sm, 2);
    addRobotTransition(6, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());
}

/**
 * A file is loaded, its functions are found by their names, and the program makes the steps itself (B2).
 */
static void testLoadAndStep(void) {
    loadRobot();

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
}

/**
 * The names that are not found are listed, and the machine is left empty: it can load another file (B13).
 */
static void testMissingFunction(void) {
    TEST_ASSERT_EQUAL_INT(CS_ERR_MISSING_FUNCTION, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot_old.json", false));
    TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, "not found: forgottenMacro (csAction_forgottenMacro); ") != NULL);

    loadRobot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
}

/**
 * The error of a blocked machine gives the code, the ID and the name of the state, until the next start (D1).
 */
static void testErrorDetail(void) {
    loadRobot();
    setConfigValid(0);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));

    const CsErrorDetail* error = csGetError(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_BLOCKED, error->m_code);
    TEST_ASSERT_EQUAL_INT(1, error->m_stateId);
    TEST_ASSERT_TRUE(strstr(error->m_message, "read") != NULL);

    csRestart(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
    TEST_ASSERT_EQUAL_STRING("", csGetError(sm)->m_message);
}

/**
 * The report handler receives each event with its user data (B17), and the error of a blocked state too.
 */
static void testReportHandler(void) {
    loadRobot();
    csSetReportHandler(sm, keepEvent, events);
    csStart(sm);

    TEST_ASSERT_EQUAL_INT(6, eventCount);
    assertEvent(0, CS_EVENT_TRANSITION, 0, CS_NO_ID);
    assertEvent(1, CS_EVENT_STATE_ENTERED, CS_NO_ID, 1);
    assertEvent(2, CS_EVENT_TRANSITION, 1, 1);
    assertEvent(3, CS_EVENT_STATE_ENTERED, CS_NO_ID, 2);
    assertEvent(4, CS_EVENT_TRANSITION, 2, 2);
    assertEvent(5, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    eventCount = 0;
    setConfigValid(0);
    csStart(sm);
    TEST_ASSERT_EQUAL_INT(3, eventCount);
    assertEvent(2, CS_EVENT_ERROR, CS_NO_ID, 1);
}

/**
 * A stop is taken by the next step, or by the next start, and the start after that one runs normally (B16).
 */
static void testStopFromOutside(void) {
    loadRobot();
    csStep(sm);
    csStop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());

    csStop(sm);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());

    resetRobot();
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
}

/**
 * A stop requested by an action ends the machine in the same step (B16).
 */
static void testStopFromAction(void) {
    buildRobot(stopRobot);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, false));

    TEST_ASSERT_EQUAL_INT(CS_STATUS_RUNNING, csStep(sm));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());
}

/**
 * Call csStep.
 * @return Its result.
 */
static int callStep(void) { return csStep(sm); }

/**
 * Call csStart.
 * @return Its result.
 */
static int callStart(void) { return csStart(sm); }

/**
 * Call csRestart.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int callRestart(void) {
    csRestart(sm);

    return CS_ERR_OK;
}

/**
 * Call csAddState, with a state that still belongs to the caller after a refusal.
 * @return Its result.
 */
static int callAddState(void) {
    State* state = csCreateState(7);
    int error = csAddState(sm, state);

    csFreeState(&state);

    return error;
}

/**
 * Call csRemoveState, with the state that is active or about to be.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int callRemoveState(void) {
    csRemoveState(sm, 1);

    return CS_ERR_OK;
}

/**
 * Call csAddTransition, with a transition that still belongs to the caller after a refusal.
 * @return Its result.
 */
static int callAddTransition(void) {
    Transition* transition = csCreateTransition(7);
    int error = csAddTransition(sm, transition);

    csFreeTransition(&transition);

    return error;
}

/**
 * Call csRemoveTransition, with the initial transition.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int callRemoveTransition(void) {
    csRemoveTransition(sm, 0);

    return CS_ERR_OK;
}

/**
 * Call csLoadJSONFile, with a file that is accepted.
 * @return Its result.
 */
static int callLoad(void) { return csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot.json", true); }

/**
 * Call csCheckStateMachineIntegrity.
 * @return Its result.
 */
static int callCheck(void) { return csCheckStateMachineIntegrity(sm, true); }

/**
 * Call csFreeStateMachine.
 * @return 1 when the pointer is kept, 0 when it is set to NULL.
 */
static int callFree(void) {
    StateMachine* machine = sm;
    csFreeStateMachine(&machine);

    return machine == sm;
}

/**
 * Call csStartTrace.
 * @return Its result.
 */
static int callStartTrace(void) { return csStartTrace(sm, 100, true); }

/**
 * Call csStopTrace.
 * @return CS_ERR_OK, as it returns nothing.
 */
static int callStopTrace(void) {
    csStopTrace(sm);

    return CS_ERR_OK;
}

static const NestedCall nestedCalls[] = {
    {"csStep", callStep, CS_STATUS_ERROR},
    {"csStart", callStart, CS_STATUS_ERROR},
    {"csRestart", callRestart, CS_ERR_OK},
    {"csAddState", callAddState, CS_ERR_NESTED_CALL},
    {"csRemoveState", callRemoveState, CS_ERR_OK},
    {"csAddTransition", callAddTransition, CS_ERR_NESTED_CALL},
    {"csRemoveTransition", callRemoveTransition, CS_ERR_OK},
    {"csLoadJSONFile", callLoad, CS_ERR_NESTED_CALL},
    {"csCheckStateMachineIntegrity", callCheck, CS_ERR_NESTED_CALL},
    {"csStartTrace", callStartTrace, CS_ERR_NESTED_CALL},
    {"csStopTrace", callStopTrace, CS_ERR_OK},
    {"csFreeStateMachine", callFree, 1},
};

/**
 * Make the nested call, if it is to be made here. Nothing is asserted: an assertion that fails would leave the step.
 * @param place Where the program is.
 */
static void callFrom(int place) {
    if (nestedCall != NULL && place == nestedPlace) {
        nestedWrongCount += nestedCall->m_call() != nestedCall->m_expected;
        nestedCount++;
    }
}

/**
 * An action that makes the nested call.
 */
static void nestInAction(void) {
    readConfig();
    callFrom(IN_ACTION);
}

/**
 * An evaluation that makes the nested call.
 * @return 1, always true.
 */
static int nestInEvaluation(void) {
    callFrom(IN_EVALUATION);

    return 1;
}

/**
 * A report handler that makes the nested call for each event.
 * @param machine The machine that reports.
 * @param event The event.
 * @param userData Not used.
 */
static void nestInReport(const StateMachine* machine, const CsEvent* event, void* userData) {
    eventCount++;
    callFrom(IN_REPORT);
}

/**
 * Build a machine with one state, that can make the nested call from its three kinds of functions.
 * @param last The evaluation of the final transition.
 */
static void buildNesting(int (*last)(void)) {
    addRobotState(1, "read", nestInAction);
    addRobotTransition(0, CS_INITIAL, 1, nestInEvaluation);
    addRobotTransition(1, 1, CS_FINAL, last);
    csSetReportHandler(sm, nestInReport, NULL);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
}

/**
 * Every function that would disturb a step is refused from an action, an evaluation and the report handler. The same
 * machine is used for all of them: it goes on, and starts again, as if they had not been called.
 */
static void testNestedCalls(void) {
    buildNesting(nestInEvaluation);

    for (int place = IN_ACTION; place < PLACE_COUNT; place++) {
        for (size_t i = 0; i < sizeof(nestedCalls) / sizeof(nestedCalls[0]); i++) {
            nestedCall = &nestedCalls[i];
            nestedPlace = place;
            nestedCount = 0;
            eventCount = 0;
            resetRobot();
            csRestart(sm);
            TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);

            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_STATUS_RUNNING, csStep(sm), nestedCall->m_name);
            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_NESTED_CALL, csGetError(sm)->m_code, nestedCall->m_name);
            TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(sm)->m_stateId);
            TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, nestedCall->m_name) == csGetError(sm)->m_message);
            TEST_ASSERT_EQUAL_INT_MESSAGE(CS_STATUS_FINISHED, csStep(sm), nestedCall->m_name);
            TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, csGetError(sm)->m_code);

            TEST_ASSERT_EQUAL_STRING("read", getRobotLog());
            TEST_ASSERT_EQUAL_INT(4, eventCount);
            TEST_ASSERT_EQUAL_INT(place == IN_ACTION ? 1 : place == IN_EVALUATION ? 2 : 4, nestedCount);
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, nestedWrongCount, nestedCall->m_name);
        }
    }

    nestedCall = NULL;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
}

/**
 * The error of the step itself is the one that csGetError gives, whether the nested call comes before it or is made
 * while it is reported (D1).
 */
static void testNestedCallAndError(void) {
    buildNesting(validConfig);
    setConfigValid(0);

    for (size_t i = 0; i < sizeof(nestedCalls) / sizeof(nestedCalls[0]); i++) {
        nestedCall = &nestedCalls[i];
        nestedPlace = IN_REPORT;
        TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
        TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_BLOCKED, csGetError(sm)->m_code, nestedCall->m_name);
        TEST_ASSERT_EQUAL_INT(1, csGetError(sm)->m_stateId);
        TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, "read") != NULL);
        TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(sm));
    }

    TEST_ASSERT_EQUAL_INT(0, nestedWrongCount);
}

/**
 * Run the other machine to its end.
 * @return Its result.
 */
static int startOther(void) { return csStart(other); }

/**
 * Make one step of the other machine.
 * @return Its result.
 */
static int stepOther(void) { return csStep(other); }

/**
 * An action of the other machine, which tries to step the one that is stepping it.
 */
static void stepBack(void) {
    moveRobot();
    nestedWrongCount += csStep(sm) != CS_STATUS_ERROR;
}

/**
 * An action of a machine may run another one, whole or step by step. The steps of the first one are still protected
 * from the functions of the other.
 */
static void testMachineInMachine(void) {
    const NestedCall start = {"csStart", startOther, CS_STATUS_FINISHED};
    const NestedCall step = {"csStep", stepOther, CS_STATUS_RUNNING};
    StateMachine* first = sm;

    other = csCreateStateMachine("other");
    sm = other;
    addRobotState(1, "back", stepBack);
    addRobotTransition(0, CS_INITIAL, 1, always);
    addRobotTransition(1, 1, CS_FINAL, always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
    sm = first;
    buildNesting(always);

    nestedCall = &start;
    nestedPlace = IN_ACTION;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(other)->m_code);

    resetRobot();
    csRestart(other);
    nestedCall = &step;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read move", getRobotLog());
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(other));

    TEST_ASSERT_EQUAL_INT(0, nestedWrongCount);
    csFreeStateMachine(&other);
}

/**
 * What stays allowed from inside a step: reading the machine, changing the report handler, and a stop request.
 * @return 0 when each function gives what is expected.
 */
static int callAllowed(void) {
    int wrongCount = strcmp(csGetName(sm), "robot") != 0;

    wrongCount += csGetError(sm)->m_code != CS_ERR_OK;
    csSetReportHandler(sm, NULL, NULL);
    csStop(sm);

    return wrongCount;
}

/**
 * The functions that do not disturb a step do their work from inside it (B16, B17).
 */
static void testAllowedInside(void) {
    const NestedCall allowed = {"allowed", callAllowed, 0};

    buildNesting(always);

    for (int place = IN_ACTION; place < PLACE_COUNT; place++) {
        csSetReportHandler(sm, nestInReport, NULL);
        nestedCall = &allowed;
        nestedPlace = place;
        nestedCount = 0;
        eventCount = 0;
        csRestart(sm);

        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStep(sm));
        TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
        TEST_ASSERT_EQUAL_INT(1, nestedCount);
        TEST_ASSERT_EQUAL_INT(place == IN_ACTION ? 2 : place == IN_EVALUATION ? 0 : 1, eventCount);
    }

    TEST_ASSERT_EQUAL_INT(0, nestedWrongCount);
}

/**
 * Save the trace.
 * @return The error code.
 */
static int saveTrace(void) { return csSaveTrace(sm, TRACE_PATH); }

/**
 * Read the trace that was saved.
 * @param text Receives the content of the file.
 * @param size The size of the text.
 */
static void readTrace(char* text, size_t size) {
    FILE* file = fopen(TRACE_PATH, "r");
    TEST_ASSERT_TRUE(file != NULL);
    text[fread(text, 1, size - 1, file)] = '\0';
    fclose(file);
}

/**
 * A run is recorded, saved, and what is saved is the file that the designer reads: the machine, then a line for each step. A change
 * from inside a step is refused, a save is not (T7, T12).
 */
static void testTrace(void) {
    const NestedCall saving = {"csSaveTrace", saveTrace, CS_ERR_OK};
    const NestedCall stopping = {"csStopTrace", callStopTrace, CS_ERR_OK};
    char text[2048];

    buildNesting(always);
    TEST_ASSERT_EQUAL_INT(CS_ERR_NO_TRACE, csSaveTrace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csStartTrace(sm, 100, true));
    nestedCall = &saving;
    nestedPlace = IN_ACTION;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csGetError(sm)->m_code);
    readTrace(text, sizeof(text));
    TEST_ASSERT_TRUE(strstr(text, "\"states\": [{\"id\": 1}]") != NULL);
    TEST_ASSERT_TRUE(strstr(text, "\"events\"") == NULL);

    nestedCall = &stopping;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_INT(CS_ERR_NESTED_CALL, csGetError(sm)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csSaveTrace(sm, TRACE_PATH));
    readTrace(text, sizeof(text));
    TEST_ASSERT_TRUE(strstr(text, "\"events\": [{\"start\": true}, {\"transition\": 0}, {\"enter\": 1}]") != NULL);
    TEST_ASSERT_TRUE(strstr(text, "\"events\": [{\"transition\": 1}, {\"end\": true}]") != NULL);
    TEST_ASSERT_EQUAL_INT(0, nestedWrongCount);
    TEST_ASSERT_EQUAL_INT(2, nestedCount);

    nestedCall = NULL;
    csStopTrace(sm);
    TEST_ASSERT_EQUAL_INT(CS_ERR_NO_TRACE, csSaveTrace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(0, remove(TRACE_PATH));
}

/**
 * Only the symbols count (B13): functions written without the macros are found too, when they have the same symbols.
 */
static void testWrittenByHand(void) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot_hand.json", true), csGetError(sm)->m_message);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("hand", getRobotLog());
}

/**
 * Every function accepts NULL for what must be given: it does nothing, and tells it when it returns something.
 */
static void testNull(void) {
    StateMachine* noMachine = NULL;
    State* noState = NULL;
    Transition* noTransition = NULL;
    State* state = csCreateState(1);
    Transition* transition = csCreateTransition(1);
    int start = 5;
    int finish = 6;

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csLoadJSONFile(NULL, CS_TEST_DATA_DIR "/robot.json", false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csLoadJSONFile(sm, NULL, false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csCheckStateMachineIntegrity(NULL, false));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddState(NULL, state));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddState(sm, NULL));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddTransition(NULL, transition));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csAddTransition(sm, NULL));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStep(NULL));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(NULL));

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csGetError(NULL)->m_code);
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetError(NULL)->m_stateId);
    TEST_ASSERT_TRUE(strlen(csGetError(NULL)->m_message) > 0);
    TEST_ASSERT_EQUAL_STRING("", csGetName(NULL));
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetStID(NULL));
    TEST_ASSERT_EQUAL_INT(0, csGetStEncapsulatedModule(NULL));
    TEST_ASSERT_EQUAL_INT(CS_NO_ID, csGetTrID(NULL));
    csGetTrInOutID(NULL, &start, &finish);
    TEST_ASSERT_EQUAL_INT(5, start);
    TEST_ASSERT_EQUAL_INT(6, finish);
    csGetTrInOutID(transition, NULL, NULL);

    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csStartTrace(NULL, 10, true));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csSaveTrace(NULL, TRACE_PATH));
    TEST_ASSERT_EQUAL_INT(CS_ERR_INVALID_ARGUMENT, csSaveTrace(sm, NULL));

    csStopTrace(NULL);
    csRestart(NULL);
    csStop(NULL);
    csSetReportHandler(NULL, NULL, NULL);
    csRemoveState(NULL, 1);
    csRemoveTransition(NULL, 1);
    csSetStName(NULL, "name");
    csSetStAction(NULL, NULL);
    csSetStEncapsulatedModule(NULL, 1);
    csSetStParent(NULL, 1);
    csSetTrInOutID(NULL, 1, 2);
    csSetTrInterrupt(NULL, true);
    csSetEvaluation(NULL, NULL);

    csFreeStateMachine(NULL);
    csFreeStateMachine(&noMachine);
    csFreeState(NULL);
    csFreeState(&noState);
    csFreeTransition(NULL);
    csFreeTransition(&noTransition);
    csFreeState(&state);
    csFreeTransition(&transition);
    TEST_ASSERT_TRUE(state == NULL);
    TEST_ASSERT_TRUE(transition == NULL);

    noMachine = csCreateStateMachine(NULL);
    TEST_ASSERT_EQUAL_STRING("", csGetName(noMachine));
    csFreeStateMachine(&noMachine);
}

/**
 * Run the scenarios.
 */
static void runScenarios(void) {
    RUN_TEST(testBuildByHand);
    RUN_TEST(testChangeByHand);
    RUN_TEST(testLoadAndStep);
    RUN_TEST(testWrittenByHand);
    RUN_TEST(testMissingFunction);
    RUN_TEST(testErrorDetail);
    RUN_TEST(testReportHandler);
    RUN_TEST(testStopFromOutside);
    RUN_TEST(testStopFromAction);
    RUN_TEST(testNestedCalls);
    RUN_TEST(testNestedCallAndError);
    RUN_TEST(testMachineInMachine);
    RUN_TEST(testAllowedInside);
    RUN_TEST(testTrace);
    RUN_TEST(testNull);
}

#endif /* SCENARIOS_H */
