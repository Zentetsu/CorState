/*
 * File: scenarios.h
 * Created Date: Tuesday, December 22nd 2026, 4:12:45 pm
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

#ifndef SCENARIOS_H
#define SCENARIOS_H

/* What a program does with the library, from one end to the other, with the public header only. This file is compiled as C
 * by test_usage_c.c and as C++ by test_usage_cpp.cpp, so both languages do exactly the same thing. It contains no cast:
 * neither language needs one. Each program first includes its own declarations of the functions of the robot. */

#include <string.h>

#include "corstate/corstate.h"
#include "unity.h"

static StateMachine* sm = NULL;
static CsEvent events[16];
static int eventCount = 0;

/**
 * Create a machine and forget the calls and the reports before each test.
 */
void setUp(void) {
    sm = csCreateStateMachine("robot");
    eventCount = 0;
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
 * Give an evaluation that is always true, and that dlsym could not find.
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
    TEST_ASSERT_EQUAL_INT(CS_ERR_MISSING_FUNCTION, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot_mangled.json", false));
    TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, "not found: forgottenLabel;") != NULL);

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
 * Run the scenarios.
 */
static void runScenarios(void) {
    RUN_TEST(testBuildByHand);
    RUN_TEST(testChangeByHand);
    RUN_TEST(testLoadAndStep);
    RUN_TEST(testMissingFunction);
    RUN_TEST(testErrorDetail);
    RUN_TEST(testReportHandler);
    RUN_TEST(testStopFromOutside);
    RUN_TEST(testStopFromAction);
}

#endif /* SCENARIOS_H */
