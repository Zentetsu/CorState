/*
 * File: engine.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

#include "engine/engine.h"

#include "integrity/parents.h"
#include "report/report.h"

/**
 * Get the innermost active state.
 * @param sm The state machine.
 * @return The ID of the state, or CS_NO_ID when nothing is active.
 */
static int getActiveID(const StateMachine* sm) { return getListSize(sm->m_statesStack) > 0 ? *(int*)sm->m_statesStack->m_tail->m_data : CS_NO_ID; }

/**
 * Check whether a stop was requested and not taken yet (B16).
 * @param sm The state machine.
 * @return Whether a stop is waiting.
 */
static bool isStopRequested(StateMachine* sm) { return atomic_load(&sm->m_stopRequested); }

/**
 * End a machine, by a final transition or by a stop request, which is used up (B12, B16).
 * @param sm The state machine.
 * @return CS_STATUS_FINISHED.
 */
static CsStatus finish(StateMachine* sm) {
    atomic_store(&sm->m_stopRequested, false);
    resetRun(sm);
    reportEvent(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    return CS_STATUS_FINISHED;
}

/**
 * Stop a machine that has no possible transition (D1).
 * @param sm The state machine.
 * @return CS_STATUS_ERROR.
 */
static CsStatus block(StateMachine* sm) {
    int id = getActiveID(sm);

    setBlockedError(sm, id != CS_NO_ID ? findState(sm, id) : NULL);
    reportEvent(sm, CS_EVENT_ERROR, CS_NO_ID, id);

    return CS_STATUS_ERROR;
}

/**
 * Run one step of a machine that is ready and has not ended ("Exact order of a step").
 * @param sm The state machine.
 * @return The status of the machine after the step.
 */
static CsStatus runStep(StateMachine* sm) {
    const Transition* transition = selectTransition(sm);

    if (isStopRequested(sm)) {
        return finish(sm);
    }

    return transition != NULL ? takeTransition(sm, transition) : block(sm);
}

/**
 * Run one step, and record it (T3). The first step of a run is the one that begins with nothing active: every other one begins in
 * a state, as a run that reaches none is over.
 * @param sm The state machine, whose trace is on.
 * @return The status of the machine after the step.
 */
static CsStatus runRecordedStep(StateMachine* sm) {
    beginRecordedStep(sm->m_recorder, getActiveID(sm) == CS_NO_ID);
    CsStatus status = runStep(sm);
    endRecordedStep(sm->m_recorder);

    return status;
}

CsStatus csStep(StateMachine* sm) {
    if (sm == NULL || refuseNestedCall(sm, NESTED_CALL_MESSAGE("csStep"))) {
        return CS_STATUS_ERROR;
    }

    if (!sm->m_ready) {
        setFixedError(sm, CS_ERR_NOT_CHECKED, "the machine is not ready: load it with csLoadJSONFile, or check it with csCheckStateMachineIntegrity");

        return CS_STATUS_ERROR;
    }

    if (sm->m_status != CS_STATUS_RUNNING) {
        return sm->m_status;
    }

    sm->m_stepping = true;
    sm->m_status = sm->m_recorder == NULL ? runStep(sm) : runRecordedStep(sm);
    sm->m_stepping = false;

    return sm->m_status;
}

CsStatus csStart(StateMachine* sm) {
    CsStatus status = CS_STATUS_RUNNING;

    if (sm == NULL || refuseNestedCall(sm, NESTED_CALL_MESSAGE("csStart"))) {
        return CS_STATUS_ERROR;
    }

    csRestart(sm);

    while (status == CS_STATUS_RUNNING) {
        status = csStep(sm);
    }

    return status;
}

void csRestart(StateMachine* sm) {
    if (sm == NULL || refuseNestedCall(sm, NESTED_CALL_MESSAGE("csRestart"))) {
        return;
    }

    clearError(sm);
    resetRun(sm);
}

void csStop(StateMachine* sm) {
    if (sm != NULL) {
        atomic_store(&sm->m_stopRequested, true);
    }
}

/**
 * Check whether a transition is the exception of D2: an interrupt X -> -X once X is done.
 * @param sm The state machine.
 * @param transition The transition.
 * @return Whether it is not to be tried.
 */
static bool isUselessExit(const StateMachine* sm, const Transition* transition) {
    return transition->m_interrupt && transition->m_idOut == -transition->m_idIn && transition->m_idIn == getActiveID(sm) && sm->m_situation == SITUATION_DONE;
}

/**
 * Try the transitions of one kind that start at the same place, in file order (B4).
 * @param sm The state machine.
 * @param idIn The place they start at.
 * @param interrupt Whether to try the interrupts, or the others.
 * @return The first one that is possible, or NULL.
 */
static const Transition* tryTransitions(StateMachine* sm, int idIn, bool interrupt) {
    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;

        if (transition->m_idIn != idIn || transition->m_interrupt != interrupt || isUselessExit(sm, transition)) {
            continue;
        }

        if (isStopRequested(sm)) {
            return NULL;
        }

        if (evaluate(transition) != 0) {
            return transition;
        }
    }

    return NULL;
}

const Transition* selectTransition(StateMachine* sm) {
    int active = getActiveID(sm);

    if (active == CS_NO_ID) {
        return tryTransitions(sm, CS_INITIAL, false);
    }

    for (const NodeList* node = sm->m_statesStack->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = tryTransitions(sm, *(int*)node->m_data, true);

        if (transition != NULL) {
            return transition;
        }
    }

    return tryTransitions(sm, sm->m_situation == SITUATION_ENTERED ? -active : active, false);
}

/**
 * Get a state that contains another one, or the state itself.
 * @param sm The state machine.
 * @param id The ID of the state.
 * @param level The number of states above the one wanted, from 0 for the outermost.
 * @return The state.
 */
static const State* getStateAtLevel(const StateMachine* sm, int id, int level) {
    const State* state = findState(sm, id);

    for (int depth = getDepth(sm, id); depth > level; depth--) {
        state = findState(sm, state->m_parentId);
    }

    return state;
}

/**
 * Leave the levels that do not contain a state, then enter those that lead to it, outermost first (B11).
 * @param sm The state machine.
 * @param id The ID of the state to reach.
 */
static void goToState(StateMachine* sm, int id) {
    while (getListSize(sm->m_statesStack) > 0 && !isInside(sm, id, getActiveID(sm))) {
        popLastToSpare(sm->m_statesStack, sm->m_spareStack);
    }

    for (int level = getListSize(sm->m_statesStack); level <= getDepth(sm, id) && !isStopRequested(sm); level++) {
        enterState(sm, getStateAtLevel(sm, id, level));
    }
}

/**
 * Leave every level inside an encapsulating state, whose inner machine is then done (B8).
 * @param sm The state machine.
 * @param id The ID of the encapsulating state, which is active.
 */
static void finishInner(StateMachine* sm, int id) {
    while (getListSize(sm->m_statesStack) > 0 && getActiveID(sm) != id) {
        popLastToSpare(sm->m_statesStack, sm->m_spareStack);
    }

    sm->m_situation = SITUATION_DONE;
    reportEvent(sm, CS_EVENT_INNER_FINISHED, CS_NO_ID, id);
}

CsStatus takeTransition(StateMachine* sm, const Transition* transition) {
    reportEvent(sm, CS_EVENT_TRANSITION, transition->m_id, getActiveID(sm));

    if (transition->m_idOut == CS_FINAL) {
        return finish(sm);
    }

    if (transition->m_idOut < 0) {
        finishInner(sm, -transition->m_idOut);
    } else {
        goToState(sm, transition->m_idOut);
    }

    return isStopRequested(sm) ? finish(sm) : CS_STATUS_RUNNING;
}

void enterState(StateMachine* sm, const State* state) {
    pushFromSpare(sm->m_statesStack, sm->m_spareStack, (void*)&state->m_id);
    sm->m_situation = state->m_encapsulatedModule ? SITUATION_ENTERED : SITUATION_NONE;
    reportEvent(sm, CS_EVENT_STATE_ENTERED, CS_NO_ID, state->m_id);

    if (!isStopRequested(sm)) {
        runAction(state);
    }
}
