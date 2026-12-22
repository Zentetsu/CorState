/*
 * File: parents.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

#include "integrity/parents.h"

#include "report/report.h"

#define PARENT_ADVICE "; no state has a `parent` key, so the machine may not be read as it was drawn: add `parent` keys"

void forgetInferredParents(StateMachine* sm) {
    for (NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        State* state = (State*)node->m_data;

        if (state->m_parentInferred) {
            state->m_parentId = CS_NO_ID;
            state->m_parentInferred = false;
        }
    }
}

bool hasParents(const StateMachine* sm) {
    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;

        if (state->m_parentId != CS_NO_ID) {
            return true;
        }
    }

    return false;
}

/**
 * Put a state, and every state reached from it, in a level. The level of a state already placed is only compared.
 * @param sm The state machine.
 * @param id The finish of a transition; an exit or the end of the machine is in no level.
 * @param parentId The state that contains the level, or CS_NO_ID for the top level.
 * @return The error code: CS_ERR_AMBIGUOUS_PARENT when a state is already in another level.
 */
static CsError placeState(StateMachine* sm, int id, int parentId) {
    if (id < 0) {
        return CS_ERR_OK;
    }

    State* state = findState(sm, id);

    if (state->m_parentInferred) {
        return state->m_parentId == parentId ? CS_ERR_OK : setError(sm, CS_ERR_AMBIGUOUS_PARENT, id, "state %d (%s) is reached at two levels" PARENT_ADVICE, id, getStateName(state));
    }

    state->m_parentId = parentId;
    state->m_parentInferred = true;

    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;

        if (transition->m_idIn == id) {
            CsError error = placeState(sm, transition->m_idOut, parentId);

            if (error != CS_ERR_OK) {
                return error;
            }
        }
    }

    return CS_ERR_OK;
}

CsError inferParents(StateMachine* sm) {
    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;
        CsError error = CS_ERR_OK;

        if (transition->m_idIn == CS_INITIAL) {
            error = placeState(sm, transition->m_idOut, CS_NO_ID);
        } else if (transition->m_idIn < 0) {
            error = placeState(sm, transition->m_idOut, -transition->m_idIn);
        }

        if (error != CS_ERR_OK) {
            return error;
        }
    }

    for (NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        ((State*)node->m_data)->m_parentInferred = true;
    }

    return CS_ERR_OK;
}

const char* getParentAdvice(const StateMachine* sm) {
    const State* first = (const State*)getFromDictIndex(sm->m_states, 0);

    return first != NULL && first->m_parentInferred ? PARENT_ADVICE : "";
}

bool isInside(const StateMachine* sm, int id, int containerId) {
    const State* state = findState(sm, id);

    while (state != NULL && state->m_parentId != CS_NO_ID) {
        if (state->m_parentId == containerId) {
            return true;
        }

        state = findState(sm, state->m_parentId);
    }

    return false;
}

int getDepth(const StateMachine* sm, int id) {
    const State* state = findState(sm, id);
    int depth = 0;

    while (state != NULL && state->m_parentId != CS_NO_ID) {
        state = findState(sm, state->m_parentId);
        depth++;
    }

    return depth;
}
