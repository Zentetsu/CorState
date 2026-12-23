/*
 * File: integrity.c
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

#include "integrity/integrity.h"

#include <stdio.h>
#include <stdlib.h>

#include "integrity/parents.h"
#include "report/report.h"

/**
 * Run the checks one after the other, up to the first refusal. The parents are inferred when none is given.
 * @param sm The state machine.
 * @param strict Whether there must be exactly one final transition.
 * @return The error code.
 */
static CsError checkAll(StateMachine* sm, bool strict) {
    CsError error = checkIDs(sm);

    if (error == CS_ERR_OK) {
        error = checkEnds(sm, strict);
    }
    if (error == CS_ERR_OK) {
        error = checkInterrupts(sm);
    }
    if (error == CS_ERR_OK) {
        error = checkFunctions(sm);
    }
    if (error == CS_ERR_OK && !hasParents(sm)) {
        error = inferParents(sm);
    }
    if (error == CS_ERR_OK) {
        error = checkParents(sm);
    }
    if (error == CS_ERR_OK) {
        error = checkExits(sm);
    }
    if (error == CS_ERR_OK) {
        error = reserveMemory(sm);
    }

    return error;
}

CsError csCheckStateMachineIntegrity(StateMachine* sm, bool strict) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (refuseNestedCall(sm, NESTED_CALL_MESSAGE("csCheckStateMachineIntegrity"))) {
        return CS_ERR_NESTED_CALL;
    }

    clearError(sm);
    resetRun(sm);
    forgetInferredParents(sm);

    CsError error = checkAll(sm, strict);
    sm->m_ready = error == CS_ERR_OK;
    sm->m_known = sm->m_known || sm->m_ready;

    return error;
}

/**
 * Check the IDs of the states (B14).
 * @param sm The state machine.
 * @return The error code.
 */
static CsError checkStateIDs(StateMachine* sm) {
    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (state->m_id < 0 || state->m_id > CS_MAX_ID) {
            return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "state %s has the ID %d: use whole numbers from 0 to %d", getStateName(state), state->m_id, CS_MAX_ID);
        }

        if (findState(sm, state->m_id) != state) {
            return setError(sm, CS_ERR_DUPLICATE_STATE, state->m_id, "two states have the ID %d: %s and %s", state->m_id, getStateName(findState(sm, state->m_id)), getStateName(state));
        }

        if (state->m_id == 0 && state->m_encapsulatedModule) {
            return setError(sm, CS_ERR_ENCAPSULATION_ZERO, 0, "the encapsulating state %s has the ID 0: -0 cannot be told from 0, use another ID", getStateName(state));
        }
    }

    return CS_ERR_OK;
}

/**
 * Check whether an end of a transition names a state that exists. Its sign does not matter here.
 * @param sm The state machine.
 * @param end The start or the finish of a transition.
 * @return Whether the state exists; true for CS_INITIAL and CS_FINAL, which name no state.
 */
static bool isKnownEnd(const StateMachine* sm, int end) { return end >= -CS_MAX_ID && end <= CS_MAX_ID && findState(sm, abs(end)) != NULL; }

/**
 * Check the IDs of the transitions, and the states they join (B14).
 * @param sm The state machine.
 * @return The error code.
 */
static CsError checkTransitionIDs(StateMachine* sm) {
    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;
        int id = transition->m_id;

        if (id < 0 || id > CS_MAX_ID) {
            return setError(sm, CS_ERR_INVALID_ID, CS_NO_ID, "a transition has the ID %d: use whole numbers from 0 to %d", id, CS_MAX_ID);
        }

        if (getFromDictKey(sm->m_transitions, &id) != transition) {
            return setError(sm, CS_ERR_DUPLICATE_TRANSITION, CS_NO_ID, "two transitions have the ID %d", id);
        }

        if (transition->m_idIn != CS_INITIAL && !isKnownEnd(sm, transition->m_idIn)) {
            return setError(sm, CS_ERR_UNKNOWN_STATE, CS_NO_ID, "transition %d starts at %d, which is not a state", id, transition->m_idIn);
        }

        if (transition->m_idOut != CS_FINAL && !isKnownEnd(sm, transition->m_idOut)) {
            return setError(sm, CS_ERR_UNKNOWN_STATE, CS_NO_ID, "transition %d goes to %d, which is not a state", id, transition->m_idOut);
        }
    }

    return CS_ERR_OK;
}

CsError checkIDs(StateMachine* sm) {
    CsError error = checkStateIDs(sm);

    return error != CS_ERR_OK ? error : checkTransitionIDs(sm);
}

CsError checkEnds(StateMachine* sm, bool strict) {
    int initialCount = 0;
    int finalCount = 0;

    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;
        initialCount += transition->m_idIn == CS_INITIAL;
        finalCount += transition->m_idOut == CS_FINAL;
    }

    if (initialCount != 1) {
        return setError(sm, CS_ERR_INITIAL_TRANSITION, CS_NO_ID, "there must be exactly one initial transition, and there are %d", initialCount);
    }

    if (strict && finalCount != 1) {
        return setError(sm, CS_ERR_FINAL_TRANSITION, CS_NO_ID, "strict: there must be exactly one final transition, and there are %d", finalCount);
    }

    return CS_ERR_OK;
}

CsError checkInterrupts(StateMachine* sm) {
    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;

        if (!transition->m_interrupt) {
            continue;
        }

        const State* origin = findState(sm, transition->m_idIn);

        if (origin == NULL || !origin->m_encapsulatedModule) {
            return setError(sm, CS_ERR_INVALID_INTERRUPT, CS_NO_ID, "transition %d is an interrupt, but it does not start at an encapsulating state", transition->m_id);
        }
    }

    return CS_ERR_OK;
}

/**
 * Write the states without action and the transitions without evaluation, separated by commas.
 * @param sm The state machine.
 * @param stream Where to write them.
 * @return Their number.
 */
static int writeMissingFunctions(const StateMachine* sm, FILE* stream) {
    int count = 0;

    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (state->m_action == NULL) {
            fprintf(stream, "%sstate %d (%s)", count > 0 ? ", " : "", state->m_id, getStateName(state));
            count++;
        }
    }

    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;

        if (transition->m_evaluation == NULL) {
            fprintf(stream, "%stransition %d", count > 0 ? ", " : "", transition->m_id);
            count++;
        }
    }

    return count;
}

CsError checkFunctions(StateMachine* sm) {
    char* text = NULL;
    size_t size = 0;
    FILE* stream = open_memstream(&text, &size);

    if (stream == NULL) {
        return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to check the machine");
    }

    int count = writeMissingFunctions(sm, stream);
    CsError error = CS_ERR_OK;

    if (fclose(stream) != 0) {
        error = setFixedError(sm, CS_ERR_NO_MEMORY, "no memory to check the machine");
    } else if (count > 0) {
        error = setError(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "without action or evaluation: %s", text);
    }

    free(text);

    return error;
}

/**
 * Check whether a state contains others: it is the parent of one, or it has an entry when the parents were inferred.
 * @param sm The state machine.
 * @param container The state.
 * @return Whether it contains others.
 */
static bool isContainer(const StateMachine* sm, const State* container) {
    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (!container->m_parentInferred && state->m_parentId == container->m_id) {
            return true;
        }
    }

    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;

        if (container->m_parentInferred && transition->m_idIn < 0 && transition->m_idIn == -container->m_id) {
            return true;
        }
    }

    return false;
}

/**
 * Check whether a state contains itself, by going up its parents. More parents than states means a loop.
 * @param sm The state machine, whose parents all exist.
 * @param state The state.
 * @return Whether the parents never end.
 */
static bool isInLoop(const StateMachine* sm, const State* state) {
    int count = 0;

    while (state->m_parentId != CS_NO_ID && count <= getDictSize(sm->m_states)) {
        state = findState(sm, state->m_parentId);
        count++;
    }

    return state->m_parentId != CS_NO_ID;
}

CsError checkParents(StateMachine* sm) {
    const char* advice = getParentAdvice(sm);

    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (state->m_parentId != CS_NO_ID && findState(sm, state->m_parentId) == NULL) {
            return setError(sm, CS_ERR_INVALID_PARENT, state->m_id, "state %d (%s) has the parent %d, which is not a state", state->m_id, getStateName(state), state->m_parentId);
        }

        if (state->m_encapsulatedModule && !isContainer(sm, state)) {
            return setError(sm, CS_ERR_INVALID_PARENT, state->m_id, "state %d (%s) is encapsulating, but contains no state%s", state->m_id, getStateName(state), advice);
        }

        if (!state->m_encapsulatedModule && isContainer(sm, state)) {
            return setError(sm, CS_ERR_INVALID_PARENT, state->m_id, "state %d (%s) contains others, but is not encapsulating%s", state->m_id, getStateName(state), advice);
        }
    }

    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (isInLoop(sm, state)) {
            return setError(sm, CS_ERR_PARENT_LOOP, state->m_id, "state %d (%s) is in states that contain each other%s", state->m_id, getStateName(state), advice);
        }
    }

    return CS_ERR_OK;
}

/**
 * Check whether an end of a transition uses -X with a state X that is not encapsulating.
 * @param sm The state machine.
 * @param end The start or the finish of a transition.
 * @return Whether it does; false for the ends that are not -X.
 */
static bool isWrongOpposite(const StateMachine* sm, int end) { return end < 0 && end != CS_FINAL && !findState(sm, -end)->m_encapsulatedModule; }

CsError checkExits(StateMachine* sm) {
    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;
        int idIn = transition->m_idIn;
        int idOut = transition->m_idOut;

        if (isWrongOpposite(sm, idIn) || isWrongOpposite(sm, idOut)) {
            return setError(sm, CS_ERR_NOT_ENCAPSULATING, CS_NO_ID, "transition %d uses %d, but state %d is not encapsulating", transition->m_id, isWrongOpposite(sm, idIn) ? idIn : idOut,
                            isWrongOpposite(sm, idIn) ? -idIn : -idOut);
        }

        if (idOut >= 0 || idOut == CS_FINAL) {
            continue;
        }

        if (idIn == CS_INITIAL) {
            return setError(sm, CS_ERR_INITIAL_TRANSITION, CS_NO_ID, "the initial transition goes to %d, the exit of a state that is not active", idOut);
        }

        if (abs(idIn) != -idOut && !isInside(sm, abs(idIn), -idOut)) {
            return setError(sm, CS_ERR_INVALID_EXIT, CS_NO_ID, "transition %d goes to %d from outside state %d%s", transition->m_id, idOut, -idOut, getParentAdvice(sm));
        }
    }

    return CS_ERR_OK;
}

CsError reserveMemory(StateMachine* sm) {
    int levels = 0;

    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        int depth = getDepth(sm, ((const State*)node->m_data)->m_id);
        levels = depth + 1 > levels ? depth + 1 : levels;
    }

    while (getListSize(sm->m_spareStack) < levels) {
        if (!addToList(sm->m_spareStack, NULL)) {
            return setFixedError(sm, CS_ERR_NO_MEMORY, "no memory for the active states");
        }
    }

    return reserveMessage(sm) ? CS_ERR_OK : setFixedError(sm, CS_ERR_NO_MEMORY, "no memory for the error messages");
}
