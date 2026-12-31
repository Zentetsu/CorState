/*
 * File: parents.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

void cs_parents_forget_inferred(cs_state_machine_t* sm) {
    for (cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        cs_state_t* state = (cs_state_t*)node->data;

        if (state->parent_inferred) {
            state->parent_id = CS_NO_ID;
            state->parent_inferred = false;
        }
    }
}

bool cs_parents_has_parents(const cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (state->parent_id != CS_NO_ID) {
            return true;
        }
    }

    return false;
}

/**
 * Put a state in a level. The level of a state already placed is only compared.
 * @param sm The state machine.
 * @param id The finish of a transition; an exit or the end of the machine is in no level.
 * @param parent_id The state that contains the level, or CS_NO_ID for the top level.
 * @param placed The states placed, completed.
 * @return The error code: CS_ERR_AMBIGUOUS_PARENT when the state is already in another level.
 */
static cs_err_t place_state(cs_state_machine_t* sm, int id, int parent_id, cs_list_t* placed) {
    if (id < 0) {
        return CS_ERR_OK;
    }

    cs_state_t* state = cs_state_machine_find_state(sm, id);

    if (state->parent_inferred) {
        return state->parent_id == parent_id ? CS_ERR_OK : cs_report_set_error(sm, CS_ERR_AMBIGUOUS_PARENT, id, "state %d (%s) is reached at two levels" PARENT_ADVICE, id, cs_state_get_name(state));
    }

    state->parent_id = parent_id;
    state->parent_inferred = true;

    return cs_generic_list_add(placed, state) ? CS_ERR_OK : cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to work out the parents");
}

/**
 * Put the first states of each level: the one that the initial transition reaches, and those that an entry -X reaches.
 * @param sm The state machine.
 * @param placed The states placed, completed.
 * @return The error code.
 */
static cs_err_t place_first_states(cs_state_machine_t* sm, cs_list_t* placed) {
    cs_err_t error = CS_ERR_OK;

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL && error == CS_ERR_OK; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (transition->id_in == CS_INITIAL) {
            error = place_state(sm, transition->id_out, CS_NO_ID, placed);
        } else if (transition->id_in < 0) {
            error = place_state(sm, transition->id_out, -transition->id_in, placed);
        }
    }

    return error;
}

/**
 * Put the states that a state reaches in its level.
 * @param sm The state machine.
 * @param origin The state, already placed.
 * @param placed The states placed, completed.
 * @return The error code.
 */
static cs_err_t place_next_states(cs_state_machine_t* sm, const cs_state_t* origin, cs_list_t* placed) {
    cs_err_t error = CS_ERR_OK;

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL && error == CS_ERR_OK; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (transition->id_in == origin->id) {
            error = place_state(sm, transition->id_out, origin->parent_id, placed);
        }
    }

    return error;
}

cs_err_t cs_parents_infer(cs_state_machine_t* sm) {
    cs_list_t* placed = cs_generic_list_create(CS_DATA_TYPE_NO_TYPE);

    if (placed == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to work out the parents");
    }

    cs_err_t error = place_first_states(sm, placed);

    for (const cs_node_list_t* node = placed->head; node != NULL && error == CS_ERR_OK; node = node->next) {
        error = place_next_states(sm, (const cs_state_t*)node->data, placed);
    }

    cs_generic_list_free(&placed);

    if (error != CS_ERR_OK) {
        return error;
    }

    for (cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        ((cs_state_t*)node->data)->parent_inferred = true;
    }

    return CS_ERR_OK;
}

const char* cs_parents_get_parent_advice(const cs_state_machine_t* sm) {
    const cs_state_t* first = (const cs_state_t*)cs_dictionary_get_by_index(sm->states, 0);

    return first != NULL && first->parent_inferred ? PARENT_ADVICE : "";
}

bool cs_parents_is_inside(const cs_state_machine_t* sm, int id, int container_id) {
    const cs_state_t* state = cs_state_machine_find_state(sm, id);

    while (state != NULL && state->parent_id != CS_NO_ID) {
        if (state->parent_id == container_id) {
            return true;
        }

        state = cs_state_machine_find_state(sm, state->parent_id);
    }

    return false;
}

int cs_parents_get_depth(const cs_state_machine_t* sm, int id) {
    const cs_state_t* state = cs_state_machine_find_state(sm, id);
    int depth = 0;

    while (state != NULL && state->parent_id != CS_NO_ID) {
        state = cs_state_machine_find_state(sm, state->parent_id);
        depth++;
    }

    return depth;
}
