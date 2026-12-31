/*
 * File: state_machine.c
 * Created Date: Friday, December 20th 2024, 2:21:44 pm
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

#include "machine/state_machine.h"

#include <stdlib.h>

/**
 * Note that a machine changed: it must be checked again, its run cannot go on, and its trace is empty (T9).
 * @param sm The state machine.
 */
static void forget_check(cs_state_machine_t* sm) {
    sm->ready = false;
    sm->known = false;
    cs_state_machine_reset_run(sm);

    if (sm->recorder != NULL) {
        cs_recorder_empty(sm->recorder);
    }
}

cs_state_machine_t* cs_create_state_machine(const char* name) {
    cs_state_machine_t* sm = (cs_state_machine_t*)malloc(sizeof(cs_state_machine_t));

    if (sm == NULL) {
        return NULL;
    }

    sm->name = (char*)name;
    sm->states = cs_dictionary_create(-1, CS_DATA_TYPE_T_INT);
    sm->transitions = cs_dictionary_create(-1, CS_DATA_TYPE_T_INT);
    sm->states_stack = cs_generic_list_create(CS_DATA_TYPE_T_INT);
    sm->data = NULL;
    sm->spare_stack = cs_generic_list_create(CS_DATA_TYPE_T_INT);
    sm->situation = SITUATION_NONE;
    sm->status = CS_STATUS_RUNNING;
    sm->ready = false;
    sm->stepping = false;
    atomic_init(&sm->stop_requested, false);
    sm->error.code = CS_ERR_OK;
    sm->error.state_id = CS_NO_ID;
    sm->error.message = "";
    sm->message = NULL;
    sm->message_size = 0;
    sm->report_handler = NULL;
    sm->report_data = NULL;
    sm->known = false;
    sm->recorder = NULL;

    if (sm->states == NULL || sm->transitions == NULL || sm->states_stack == NULL || sm->spare_stack == NULL) {
        cs_dictionary_free(&sm->states);
        cs_dictionary_free(&sm->transitions);
        cs_generic_list_free(&sm->states_stack);
        cs_generic_list_free(&sm->spare_stack);
        free(sm);

        return NULL;
    }

    return sm;
}

const char* cs_get_name(const cs_state_machine_t* sm) { return sm != NULL && sm->name != NULL ? sm->name : ""; }

bool cs_state_machine_refuse_nested_call(cs_state_machine_t* sm, const char* message) {
    if (sm->stepping && sm->error.code == CS_ERR_OK) {
        sm->error.code = CS_ERR_NESTED_CALL;
        sm->error.state_id = CS_NO_ID;
        sm->error.message = message;
    }

    return sm->stepping;
}

cs_state_t* cs_state_machine_find_state(const cs_state_machine_t* sm, int id) { return (cs_state_t*)cs_dictionary_get_by_key(sm->states, &id); }

cs_err_t cs_add_state(cs_state_machine_t* sm, cs_state_t* state) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_add_state"))) {
        return CS_ERR_NESTED_CALL;
    }

    if (state == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (state->owned) {
        return CS_ERR_ALREADY_ADDED;
    }

    forget_check(sm);
    state->owned = cs_dictionary_add(sm->states, state, (void*)&state->id);

    return state->owned ? CS_ERR_OK : CS_ERR_NO_MEMORY;
}

void cs_remove_state(cs_state_machine_t* sm, int id) {
    if (sm == NULL || cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_remove_state"))) {
        return;
    }

    cs_state_t* state = cs_state_machine_find_state(sm, id);

    if (state == NULL) {
        return;
    }

    forget_check(sm);
    cs_dictionary_remove_by_key(sm->states, &id);
    state->owned = false;
    cs_free_state(&state);
}

cs_err_t cs_add_transition(cs_state_machine_t* sm, cs_transition_t* transition) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_add_transition"))) {
        return CS_ERR_NESTED_CALL;
    }

    if (transition == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (transition->owned) {
        return CS_ERR_ALREADY_ADDED;
    }

    forget_check(sm);
    transition->owned = cs_dictionary_add(sm->transitions, transition, (void*)&transition->id);

    return transition->owned ? CS_ERR_OK : CS_ERR_NO_MEMORY;
}

void cs_remove_transition(cs_state_machine_t* sm, int id) {
    if (sm == NULL || cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_remove_transition"))) {
        return;
    }

    cs_transition_t* transition = (cs_transition_t*)cs_dictionary_get_by_key(sm->transitions, &id);

    if (transition == NULL) {
        return;
    }

    forget_check(sm);
    cs_dictionary_remove_by_key(sm->transitions, &id);
    transition->owned = false;
    cs_free_transition(&transition);
}

void cs_state_machine_reset_run(cs_state_machine_t* sm) {
    while (cs_generic_list_get_size(sm->states_stack) > 0) {
        cs_generic_list_pop_last_to_spare(sm->states_stack, sm->spare_stack);
    }

    sm->situation = SITUATION_NONE;
    sm->status = CS_STATUS_RUNNING;
}

void cs_state_machine_empty(cs_state_machine_t* sm) {
    forget_check(sm);

    while (cs_dictionary_get_size(sm->states) > 0) {
        cs_state_t* state = (cs_state_t*)cs_dictionary_get_by_index(sm->states, 0);
        cs_dictionary_remove_by_index(sm->states, 0);
        state->owned = false;
        cs_free_state(&state);
    }

    while (cs_dictionary_get_size(sm->transitions) > 0) {
        cs_transition_t* transition = (cs_transition_t*)cs_dictionary_get_by_index(sm->transitions, 0);
        cs_dictionary_remove_by_index(sm->transitions, 0);
        transition->owned = false;
        cs_free_transition(&transition);
    }

    cJSON_Delete(sm->data);
    sm->data = NULL;
}

void cs_free_state_machine(cs_state_machine_t** sm) {
    if (sm != NULL && *sm != NULL && !cs_state_machine_refuse_nested_call(*sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_free_state_machine"))) {
        cs_state_machine_empty(*sm);
        cs_dictionary_free(&((*sm)->states));
        cs_dictionary_free(&((*sm)->transitions));
        cs_generic_list_free(&((*sm)->states_stack));
        cs_generic_list_free(&((*sm)->spare_stack));
        cs_recorder_free(&(*sm)->recorder);
        free((*sm)->message);
        free(*sm);

        *sm = NULL;
    }
}
