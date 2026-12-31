/*
 * File: integrity.c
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
static cs_err_t check_all(cs_state_machine_t* sm, bool strict) {
    cs_err_t error = cs_integrity_check_ids(sm);

    if (error == CS_ERR_OK) {
        error = cs_integrity_check_ends(sm, strict);
    }
    if (error == CS_ERR_OK) {
        error = cs_integrity_check_interrupts(sm);
    }
    if (error == CS_ERR_OK) {
        error = cs_integrity_check_functions(sm);
    }
    if (error == CS_ERR_OK && !cs_parents_has_parents(sm)) {
        error = cs_parents_infer(sm);
    }
    if (error == CS_ERR_OK) {
        error = cs_integrity_check_parents(sm);
    }
    if (error == CS_ERR_OK) {
        error = cs_integrity_check_exits(sm);
    }
    if (error == CS_ERR_OK) {
        error = cs_integrity_reserve_memory(sm);
    }

    return error;
}

cs_err_t cs_check_state_machine_integrity(cs_state_machine_t* sm, bool strict) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_check_state_machine_integrity"))) {
        return CS_ERR_NESTED_CALL;
    }

    cs_report_clear_error(sm);
    cs_state_machine_reset_run(sm);
    cs_parents_forget_inferred(sm);

    cs_err_t error = check_all(sm, strict);
    sm->ready = error == CS_ERR_OK;
    sm->known = sm->known || sm->ready;

    return error;
}

/**
 * Check the IDs of the states (B14).
 * @param sm The state machine.
 * @return The error code.
 */
static cs_err_t check_state_ids(cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (state->id < 0 || state->id > CS_MAX_ID) {
            return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "state %s has the ID %d: use whole numbers from 0 to %d", cs_state_get_name(state), state->id, CS_MAX_ID);
        }

        if (cs_state_machine_find_state(sm, state->id) != state) {
            return cs_report_set_error(sm, CS_ERR_DUPLICATE_STATE, state->id, "two states have the ID %d: %s and %s", state->id, cs_state_get_name(cs_state_machine_find_state(sm, state->id)),
                                       cs_state_get_name(state));
        }

        if (state->id == 0 && state->encapsulated_module) {
            return cs_report_set_error(sm, CS_ERR_ENCAPSULATION_ZERO, 0, "the encapsulating state %s has the ID 0: -0 cannot be told from 0, use another ID", cs_state_get_name(state));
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
static bool is_known_end(const cs_state_machine_t* sm, int end) { return end >= -CS_MAX_ID && end <= CS_MAX_ID && cs_state_machine_find_state(sm, abs(end)) != NULL; }

/**
 * Check the IDs of the transitions, and the states they join (B14).
 * @param sm The state machine.
 * @return The error code.
 */
static cs_err_t check_transition_ids(cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;
        int id = transition->id;

        if (id < 0 || id > CS_MAX_ID) {
            return cs_report_set_error(sm, CS_ERR_INVALID_ID, CS_NO_ID, "a transition has the ID %d: use whole numbers from 0 to %d", id, CS_MAX_ID);
        }

        if (cs_dictionary_get_by_key(sm->transitions, &id) != transition) {
            return cs_report_set_error(sm, CS_ERR_DUPLICATE_TRANSITION, CS_NO_ID, "two transitions have the ID %d", id);
        }

        if (transition->id_in != CS_INITIAL && !is_known_end(sm, transition->id_in)) {
            return cs_report_set_error(sm, CS_ERR_UNKNOWN_STATE, CS_NO_ID, "transition %d starts at %d, which is not a state", id, transition->id_in);
        }

        if (transition->id_out != CS_FINAL && !is_known_end(sm, transition->id_out)) {
            return cs_report_set_error(sm, CS_ERR_UNKNOWN_STATE, CS_NO_ID, "transition %d goes to %d, which is not a state", id, transition->id_out);
        }
    }

    return CS_ERR_OK;
}

cs_err_t cs_integrity_check_ids(cs_state_machine_t* sm) {
    cs_err_t error = check_state_ids(sm);

    return error != CS_ERR_OK ? error : check_transition_ids(sm);
}

cs_err_t cs_integrity_check_ends(cs_state_machine_t* sm, bool strict) {
    int initial_count = 0;
    int final_count = 0;

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;
        initial_count += transition->id_in == CS_INITIAL;
        final_count += transition->id_out == CS_FINAL;
    }

    if (initial_count != 1) {
        return cs_report_set_error(sm, CS_ERR_INITIAL_TRANSITION, CS_NO_ID, "there must be exactly one initial transition, and there are %d", initial_count);
    }

    if (strict && final_count != 1) {
        return cs_report_set_error(sm, CS_ERR_FINAL_TRANSITION, CS_NO_ID, "strict: there must be exactly one final transition, and there are %d", final_count);
    }

    return CS_ERR_OK;
}

cs_err_t cs_integrity_check_interrupts(cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (!transition->interrupt) {
            continue;
        }

        const cs_state_t* origin = cs_state_machine_find_state(sm, transition->id_in);

        if (origin == NULL || !origin->encapsulated_module) {
            return cs_report_set_error(sm, CS_ERR_INVALID_INTERRUPT, CS_NO_ID, "transition %d is an interrupt, but it does not start at an encapsulating state", transition->id);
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
static int write_missing_functions(const cs_state_machine_t* sm, FILE* stream) {
    int count = 0;

    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (state->action == NULL) {
            fprintf(stream, "%sstate %d (%s)", count > 0 ? ", " : "", state->id, cs_state_get_name(state));
            count++;
        }
    }

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (transition->evaluation == NULL) {
            fprintf(stream, "%stransition %d", count > 0 ? ", " : "", transition->id);
            count++;
        }
    }

    return count;
}

cs_err_t cs_integrity_check_functions(cs_state_machine_t* sm) {
    char* text = NULL;
    size_t size = 0;
    FILE* stream = open_memstream(&text, &size);

    if (stream == NULL) {
        return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to check the machine");
    }

    int count = write_missing_functions(sm, stream);
    cs_err_t error = CS_ERR_OK;

    if (fclose(stream) != 0) {
        error = cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory to check the machine");
    } else if (count > 0) {
        error = cs_report_set_error(sm, CS_ERR_MISSING_FUNCTION, CS_NO_ID, "without action or evaluation: %s", text);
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
static bool is_container(const cs_state_machine_t* sm, const cs_state_t* container) {
    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (!container->parent_inferred && state->parent_id == container->id) {
            return true;
        }
    }

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (container->parent_inferred && transition->id_in < 0 && transition->id_in == -container->id) {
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
static bool is_in_loop(const cs_state_machine_t* sm, const cs_state_t* state) {
    int count = 0;

    while (state->parent_id != CS_NO_ID && count <= cs_dictionary_get_size(sm->states)) {
        state = cs_state_machine_find_state(sm, state->parent_id);
        count++;
    }

    return state->parent_id != CS_NO_ID;
}

cs_err_t cs_integrity_check_parents(cs_state_machine_t* sm) {
    const char* advice = cs_parents_get_parent_advice(sm);

    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (state->parent_id != CS_NO_ID && cs_state_machine_find_state(sm, state->parent_id) == NULL) {
            return cs_report_set_error(sm, CS_ERR_INVALID_PARENT, state->id, "state %d (%s) has the parent %d, which is not a state", state->id, cs_state_get_name(state), state->parent_id);
        }

        if (state->encapsulated_module && !is_container(sm, state)) {
            return cs_report_set_error(sm, CS_ERR_INVALID_PARENT, state->id, "state %d (%s) is encapsulating, but contains no state%s", state->id, cs_state_get_name(state), advice);
        }

        if (!state->encapsulated_module && is_container(sm, state)) {
            return cs_report_set_error(sm, CS_ERR_INVALID_PARENT, state->id, "state %d (%s) contains others, but is not encapsulating%s", state->id, cs_state_get_name(state), advice);
        }
    }

    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        const cs_state_t* state = (const cs_state_t*)node->data;

        if (is_in_loop(sm, state)) {
            return cs_report_set_error(sm, CS_ERR_PARENT_LOOP, state->id, "state %d (%s) is in states that contain each other%s", state->id, cs_state_get_name(state), advice);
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
static bool is_wrong_opposite(const cs_state_machine_t* sm, int end) { return end < 0 && end != CS_FINAL && !cs_state_machine_find_state(sm, -end)->encapsulated_module; }

cs_err_t cs_integrity_check_exits(cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;
        int id_in = transition->id_in;
        int id_out = transition->id_out;

        if (is_wrong_opposite(sm, id_in) || is_wrong_opposite(sm, id_out)) {
            return cs_report_set_error(sm, CS_ERR_NOT_ENCAPSULATING, CS_NO_ID, "transition %d uses %d, but state %d is not encapsulating", transition->id,
                                       is_wrong_opposite(sm, id_in) ? id_in : id_out, is_wrong_opposite(sm, id_in) ? -id_in : -id_out);
        }

        if (id_out >= 0 || id_out == CS_FINAL) {
            continue;
        }

        if (id_in == CS_INITIAL) {
            return cs_report_set_error(sm, CS_ERR_INITIAL_TRANSITION, CS_NO_ID, "the initial transition goes to %d, the exit of a state that is not active", id_out);
        }

        if (abs(id_in) != -id_out && !cs_parents_is_inside(sm, abs(id_in), -id_out)) {
            return cs_report_set_error(sm, CS_ERR_INVALID_EXIT, CS_NO_ID, "transition %d goes to %d from outside state %d%s", transition->id, id_out, -id_out, cs_parents_get_parent_advice(sm));
        }
    }

    return CS_ERR_OK;
}

cs_err_t cs_integrity_reserve_memory(cs_state_machine_t* sm) {
    int levels = 0;

    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        int depth = cs_parents_get_depth(sm, ((const cs_state_t*)node->data)->id);
        levels = depth + 1 > levels ? depth + 1 : levels;
    }

    while (cs_generic_list_get_size(sm->spare_stack) < levels) {
        if (!cs_generic_list_add(sm->spare_stack, NULL)) {
            return cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory for the active states");
        }
    }

    return cs_report_reserve_message(sm) ? CS_ERR_OK : cs_report_set_fixed_error(sm, CS_ERR_NO_MEMORY, "no memory for the error messages");
}
