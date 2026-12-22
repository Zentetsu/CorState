/*
 * File: stateMachine.c
 * Created Date: Friday, December 20th 2024, 2:21:44 pm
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
 * Copyright (c) 2024 Zentetsu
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

#include "machine/stateMachine.h"

#include <stdlib.h>

/**
 * Note that a machine changed: it must be checked again, and its run cannot go on.
 * @param sm The state machine.
 */
static void forgetCheck(StateMachine* sm) {
    sm->m_ready = false;
    resetRun(sm);
}

StateMachine* csCreateStateMachine(const char* name) {
    StateMachine* sm = (StateMachine*)malloc(sizeof(StateMachine));

    if (sm == NULL) {
        return NULL;
    }

    sm->m_name = (char*)name;
    sm->m_states = createDict(-1, T_INT);
    sm->m_transitions = createDict(-1, T_INT);
    sm->m_statesStack = createList(T_INT);
    sm->m_data = NULL;
    sm->m_spareStack = createList(T_INT);
    sm->m_situation = SITUATION_NONE;
    sm->m_status = CS_STATUS_RUNNING;
    sm->m_ready = false;
    atomic_init(&sm->m_stopRequested, false);
    sm->m_error.m_code = CS_ERR_OK;
    sm->m_error.m_stateId = CS_NO_ID;
    sm->m_error.m_message = "";
    sm->m_message = NULL;
    sm->m_messageSize = 0;
    sm->m_reportHandler = NULL;
    sm->m_reportData = NULL;

    if (sm->m_states == NULL || sm->m_transitions == NULL || sm->m_statesStack == NULL || sm->m_spareStack == NULL) {
        freeDict(&sm->m_states);
        freeDict(&sm->m_transitions);
        freeList(&sm->m_statesStack);
        freeList(&sm->m_spareStack);
        free(sm);

        return NULL;
    }

    return sm;
}

const char* csGetName(const StateMachine* sm) { return sm->m_name; }

State* findState(const StateMachine* sm, int id) { return (State*)getFromDictKey(sm->m_states, &id); }

CsError csAddState(StateMachine* sm, State* state) {
    if (state == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    forgetCheck(sm);

    return addToDict(sm->m_states, state, (void*)&state->m_id) ? CS_ERR_OK : CS_ERR_NO_MEMORY;
}

void csRemoveState(StateMachine* sm, int id) {
    State* state = findState(sm, id);

    if (state == NULL) {
        return;
    }

    forgetCheck(sm);
    removeFromDictKey(sm->m_states, &id);
    csFreeState(&state);
}

CsError csAddTransition(StateMachine* sm, Transition* transition) {
    if (transition == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    forgetCheck(sm);

    return addToDict(sm->m_transitions, transition, (void*)&transition->m_id) ? CS_ERR_OK : CS_ERR_NO_MEMORY;
}

void csRemoveTransition(StateMachine* sm, int id) {
    Transition* transition = (Transition*)getFromDictKey(sm->m_transitions, &id);

    if (transition == NULL) {
        return;
    }

    forgetCheck(sm);
    removeFromDictKey(sm->m_transitions, &id);
    csFreeTransition(&transition);
}

void resetRun(StateMachine* sm) {
    while (getListSize(sm->m_statesStack) > 0) {
        popLastToSpare(sm->m_statesStack, sm->m_spareStack);
    }

    sm->m_situation = SITUATION_NONE;
    sm->m_status = CS_STATUS_RUNNING;
}

void emptyStateMachine(StateMachine* sm) {
    forgetCheck(sm);

    while (getDictSize(sm->m_states) > 0) {
        State* state = (State*)getFromDictIndex(sm->m_states, 0);
        removeFromDictIndex(sm->m_states, 0);
        csFreeState(&state);
    }

    while (getDictSize(sm->m_transitions) > 0) {
        Transition* transition = (Transition*)getFromDictIndex(sm->m_transitions, 0);
        removeFromDictIndex(sm->m_transitions, 0);
        csFreeTransition(&transition);
    }

    cJSON_Delete(sm->m_data);
    sm->m_data = NULL;
}

void csFreeStateMachine(StateMachine** sm) {
    if (*sm != NULL) {
        emptyStateMachine(*sm);
        freeDict(&((*sm)->m_states));
        freeDict(&((*sm)->m_transitions));
        freeList(&((*sm)->m_statesStack));
        freeList(&((*sm)->m_spareStack));
        free((*sm)->m_message);
        free(*sm);

        *sm = NULL;
    }
}
