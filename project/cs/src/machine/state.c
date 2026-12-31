/*
 * File: state.c
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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

cs_state_t* cs_create_state(int id) {
    cs_state_t* st = (cs_state_t*)malloc(sizeof(cs_state_t));

    if (st == NULL) {
        return NULL;
    }

    st->id = id;
    st->action = NULL;
    st->encapsulated_module = 0;
    st->name = NULL;
    st->parent_id = CS_NO_ID;
    st->parent_inferred = false;
    st->owned = false;

    return st;
}

int cs_get_st_id(const cs_state_t* state) { return state != NULL ? state->id : CS_NO_ID; }

void cs_set_st_name(cs_state_t* state, const char* name) {
    if (state != NULL) {
        state->name = name;
    }
}

void cs_set_st_action(cs_state_t* state, void (*fct)(void)) {
    if (state != NULL) {
        state->action = fct;
    }
}

void cs_set_st_encapsulated_module(cs_state_t* state, char encapsulated_module) {
    if (state != NULL) {
        state->encapsulated_module = encapsulated_module;
    }
}

char cs_get_st_encapsulated_module(const cs_state_t* state) { return state != NULL ? state->encapsulated_module : 0; }

void cs_set_st_parent(cs_state_t* state, int parent_id) {
    if (state != NULL) {
        state->parent_id = parent_id;
        state->parent_inferred = false;
    }
}

const char* cs_state_get_name(const cs_state_t* state) { return state->name != NULL ? state->name : "unnamed"; }

void cs_state_run_action(const cs_state_t* state) {
    if (state->action != NULL) {
        state->action();
    }
}

void cs_free_state(cs_state_t** state) {
    if (state != NULL && *state != NULL && !(*state)->owned) {
        free(*state);
        *state = NULL;
    }
}
