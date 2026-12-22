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
    sm->m_parentsInferred = false;
    atomic_init(&sm->m_stopRequested, false);
    sm->m_error.m_code = CS_ERR_OK;
    sm->m_error.m_stateId = CS_NO_ID;
    sm->m_error.m_message = "";
    sm->m_message = NULL;
    sm->m_messageSize = 0;
    sm->m_reportHandler = NULL;
    sm->m_reportData = NULL;

    return sm;
}

const char* csGetName(const StateMachine* sm) { return sm->m_name; }

CsError csAddState(StateMachine* sm, State* state) {
    if (state == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    sm->m_ready = false;
    addToDict(sm->m_states, state, (void*)&state->m_id);

    return CS_ERR_OK;
}

void csRemoveState(StateMachine* sm, int id) {
    sm->m_ready = false;
    removeFromDictKey(sm->m_states, (void*)&id);
}

CsError csAddTransition(StateMachine* sm, Transition* transition) {
    if (transition == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    sm->m_ready = false;
    addToDict(sm->m_transitions, transition, (void*)&transition->m_id);

    return CS_ERR_OK;
}

void csRemoveTransition(StateMachine* sm, int id) {
    sm->m_ready = false;
    removeFromDictKey(sm->m_transitions, (void*)&id);
}

void csFreeStateMachine(StateMachine** sm) {
    if (*sm != NULL) {
        State* st = NULL;
        for (int i = 0; i < (*sm)->m_states->m_size; i++) {
            st = (State*)getFromDictIndex((*sm)->m_states, i);
            csFreeState((State**)&st);
        }

        Transition* tr = NULL;
        for (int i = 0; i < (*sm)->m_transitions->m_size; i++) {
            tr = (Transition*)getFromDictIndex((*sm)->m_transitions, i);
            csFreeTransition((Transition**)&tr);
        }

        if ((*sm)->m_data != NULL) {
            cJSON_Delete((*sm)->m_data);
        }

        freeDict(&((*sm)->m_states));
        freeDict(&((*sm)->m_transitions));
        freeList(&((*sm)->m_statesStack));
        freeList(&((*sm)->m_spareStack));
        free((*sm)->m_message);
        free(*sm);

        *sm = NULL;
    }
}
