/*
 * File: state.c
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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

#include "machine/state.h"

#include <stdlib.h>

State* csCreateState(int id) {
    State* st = (State*)malloc(sizeof(State));

    if (st == NULL) {
        return NULL;
    }

    st->m_id = id;
    st->m_action = NULL;
    st->m_encapsulatedModule = 0;
    st->m_name = NULL;
    st->m_parentId = CS_NO_ID;
    st->m_parentInferred = false;
    st->m_owned = false;

    return st;
}

int csGetStID(const State* state) { return state != NULL ? state->m_id : CS_NO_ID; }

void csSetStName(State* state, const char* name) {
    if (state != NULL) {
        state->m_name = name;
    }
}

void csSetStAction(State* state, void (*fct)(void)) {
    if (state != NULL) {
        state->m_action = fct;
    }
}

void csSetStEncapsulatedModule(State* state, char encapsulatedModule) {
    if (state != NULL) {
        state->m_encapsulatedModule = encapsulatedModule;
    }
}

char csGetStEncapsulatedModule(const State* state) { return state != NULL ? state->m_encapsulatedModule : 0; }

void csSetStParent(State* state, int parentId) {
    if (state != NULL) {
        state->m_parentId = parentId;
        state->m_parentInferred = false;
    }
}

const char* getStateName(const State* state) { return state->m_name != NULL ? state->m_name : "unnamed"; }

void runAction(const State* state) {
    if (state->m_action != NULL) {
        state->m_action();
    }
}

void csFreeState(State** state) {
    if (state != NULL && *state != NULL && !(*state)->m_owned) {
        free(*state);
        *state = NULL;
    }
}
