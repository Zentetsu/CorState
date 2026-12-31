/*
 * File: engine.c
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

#include "engine/engine.h"

#include "integrity/parents.h"
#include "report/report.h"

/**
 * Get the innermost active state.
 * @param sm The state machine.
 * @return The ID of the state, or CS_NO_ID when nothing is active.
 */
static int get_active_id(const cs_state_machine_t* sm) { return cs_generic_list_get_size(sm->states_stack) > 0 ? *(int*)sm->states_stack->tail->data : CS_NO_ID; }

/**
 * Check whether a stop was requested and not taken yet (B16).
 * @param sm The state machine.
 * @return Whether a stop is waiting.
 */
static bool is_stop_requested(cs_state_machine_t* sm) { return atomic_load(&sm->stop_requested); }

/**
 * End a machine, by a final transition or by a stop request, which is used up (B12, B16).
 * @param sm The state machine.
 * @return CS_STATUS_FINISHED.
 */
static cs_status_t finish(cs_state_machine_t* sm) {
    atomic_store(&sm->stop_requested, false);
    cs_state_machine_reset_run(sm);
    cs_report_event(sm, CS_EVENT_END, CS_NO_ID, CS_NO_ID);

    return CS_STATUS_FINISHED;
}

/**
 * Stop a machine that has no possible transition (D1).
 * @param sm The state machine.
 * @return CS_STATUS_ERROR.
 */
static cs_status_t block(cs_state_machine_t* sm) {
    int id = get_active_id(sm);

    cs_report_set_blocked_error(sm, id != CS_NO_ID ? cs_state_machine_find_state(sm, id) : NULL);
    cs_report_event(sm, CS_EVENT_ERROR, CS_NO_ID, id);

    return CS_STATUS_ERROR;
}

/**
 * Run one step of a machine that is ready and has not ended ("Exact order of a step").
 * @param sm The state machine.
 * @return The status of the machine after the step.
 */
static cs_status_t run_step(cs_state_machine_t* sm) {
    const cs_transition_t* transition = cs_engine_select_transition(sm);

    if (is_stop_requested(sm)) {
        return finish(sm);
    }

    return transition != NULL ? cs_engine_take_transition(sm, transition) : block(sm);
}

/**
 * Run one step, and record it (T3). The first step of a run is the one that begins with nothing active: every other one begins in
 * a state, as a run that reaches none is over.
 * @param sm The state machine, whose trace is on.
 * @return The status of the machine after the step.
 */
static cs_status_t run_recorded_step(cs_state_machine_t* sm) {
    cs_recorder_begin_recorded_step(sm->recorder, get_active_id(sm) == CS_NO_ID);
    cs_status_t status = run_step(sm);
    cs_recorder_end_recorded_step(sm->recorder);

    return status;
}

cs_status_t cs_step(cs_state_machine_t* sm) {
    if (sm == NULL || cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_step"))) {
        return CS_STATUS_ERROR;
    }

    if (!sm->ready) {
        cs_report_set_fixed_error(sm, CS_ERR_NOT_CHECKED, "the machine is not ready: load it with cs_load_json_file, or check it with cs_check_state_machine_integrity");

        return CS_STATUS_ERROR;
    }

    if (sm->status != CS_STATUS_RUNNING) {
        return sm->status;
    }

    sm->stepping = true;
    sm->status = sm->recorder == NULL ? run_step(sm) : run_recorded_step(sm);
    sm->stepping = false;

    return sm->status;
}

cs_status_t cs_start(cs_state_machine_t* sm) {
    cs_status_t status = CS_STATUS_RUNNING;

    if (sm == NULL || cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_start"))) {
        return CS_STATUS_ERROR;
    }

    cs_restart(sm);

    while (status == CS_STATUS_RUNNING) {
        status = cs_step(sm);
    }

    return status;
}

void cs_restart(cs_state_machine_t* sm) {
    if (sm == NULL || cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_restart"))) {
        return;
    }

    cs_report_clear_error(sm);
    cs_state_machine_reset_run(sm);
}

void cs_stop(cs_state_machine_t* sm) {
    if (sm != NULL) {
        atomic_store(&sm->stop_requested, true);
    }
}

/**
 * Check whether a transition is the exception of D2: an interrupt X -> -X once X is done.
 * @param sm The state machine.
 * @param transition The transition.
 * @return Whether it is not to be tried.
 */
static bool is_useless_exit(const cs_state_machine_t* sm, const cs_transition_t* transition) {
    return transition->interrupt && transition->id_out == -transition->id_in && transition->id_in == get_active_id(sm) && sm->situation == SITUATION_DONE;
}

/**
 * Try the transitions of one kind that start at the same place, in file order (B4).
 * @param sm The state machine.
 * @param id_in The place they start at.
 * @param interrupt Whether to try the interrupts, or the others.
 * @return The first one that is possible, or NULL.
 */
static const cs_transition_t* try_transitions(cs_state_machine_t* sm, int id_in, bool interrupt) {
    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;

        if (transition->id_in != id_in || transition->interrupt != interrupt || is_useless_exit(sm, transition)) {
            continue;
        }

        if (is_stop_requested(sm)) {
            return NULL;
        }

        if (cs_transition_evaluate(transition) != 0) {
            return transition;
        }
    }

    return NULL;
}

const cs_transition_t* cs_engine_select_transition(cs_state_machine_t* sm) {
    int active = get_active_id(sm);

    if (active == CS_NO_ID) {
        return try_transitions(sm, CS_INITIAL, false);
    }

    for (const cs_node_list_t* node = sm->states_stack->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = try_transitions(sm, *(int*)node->data, true);

        if (transition != NULL) {
            return transition;
        }
    }

    return try_transitions(sm, sm->situation == SITUATION_ENTERED ? -active : active, false);
}

/**
 * Get a state that contains another one, or the state itself.
 * @param sm The state machine.
 * @param id The ID of the state.
 * @param level The number of states above the one wanted, from 0 for the outermost.
 * @return The state.
 */
static const cs_state_t* get_state_at_level(const cs_state_machine_t* sm, int id, int level) {
    const cs_state_t* state = cs_state_machine_find_state(sm, id);

    for (int depth = cs_parents_get_depth(sm, id); depth > level; depth--) {
        state = cs_state_machine_find_state(sm, state->parent_id);
    }

    return state;
}

/**
 * Leave the levels that do not contain a state, then enter those that lead to it, outermost first (B11).
 * @param sm The state machine.
 * @param id The ID of the state to reach.
 */
static void go_to_state(cs_state_machine_t* sm, int id) {
    while (cs_generic_list_get_size(sm->states_stack) > 0 && !cs_parents_is_inside(sm, id, get_active_id(sm))) {
        cs_generic_list_pop_last_to_spare(sm->states_stack, sm->spare_stack);
    }

    for (int level = cs_generic_list_get_size(sm->states_stack); level <= cs_parents_get_depth(sm, id) && !is_stop_requested(sm); level++) {
        cs_engine_enter_state(sm, get_state_at_level(sm, id, level));
    }
}

/**
 * Leave every level inside an encapsulating state, whose inner machine is then done (B8).
 * @param sm The state machine.
 * @param id The ID of the encapsulating state, which is active.
 */
static void finish_inner(cs_state_machine_t* sm, int id) {
    while (cs_generic_list_get_size(sm->states_stack) > 0 && get_active_id(sm) != id) {
        cs_generic_list_pop_last_to_spare(sm->states_stack, sm->spare_stack);
    }

    sm->situation = SITUATION_DONE;
    cs_report_event(sm, CS_EVENT_INNER_FINISHED, CS_NO_ID, id);
}

cs_status_t cs_engine_take_transition(cs_state_machine_t* sm, const cs_transition_t* transition) {
    cs_report_event(sm, CS_EVENT_TRANSITION, transition->id, get_active_id(sm));

    if (transition->id_out == CS_FINAL) {
        return finish(sm);
    }

    if (transition->id_out < 0) {
        finish_inner(sm, -transition->id_out);
    } else {
        go_to_state(sm, transition->id_out);
    }

    return is_stop_requested(sm) ? finish(sm) : CS_STATUS_RUNNING;
}

void cs_engine_enter_state(cs_state_machine_t* sm, const cs_state_t* state) {
    cs_generic_list_push_from_spare(sm->states_stack, sm->spare_stack, (void*)&state->id);
    sm->situation = state->encapsulated_module ? SITUATION_ENTERED : SITUATION_NONE;
    cs_report_event(sm, CS_EVENT_STATE_ENTERED, CS_NO_ID, state->id);

    if (!is_stop_requested(sm)) {
        cs_state_run_action(state);
    }
}
