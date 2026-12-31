/*
 * File: state_machine.h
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

#ifndef CS_STATE_MACHINE_H
#define CS_STATE_MACHINE_H

#include <stdatomic.h>
#include <stddef.h>

#include "container/dictionary.h"
#include "container/generic_list.h"
#include "corstate/corstate.h"
#include "machine/state.h"
#include "machine/transition.h"
#include "trace/recorder.h"
#include "vendor/cjson/cJSON.h"

/* Where the innermost active state is, when it is encapsulating ("Exact order of a step"). It is running when it is
 * active without being the innermost one. */
typedef enum {
    SITUATION_NONE,    /* not encapsulating, or nothing is active */
    SITUATION_ENTERED, /* nothing inside has started */
    SITUATION_DONE     /* its inner machine reached its exit */
} cs_situation_t;

typedef struct cs_state_machine {
    char* name;
    cs_dict_t* states;
    cs_dict_t* transitions;
    cs_list_t* states_stack; /* the ID of every active state, outermost first; the last one is the innermost */
    cJSON* data;
    cs_list_t* spare_stack; /* the nodes states_stack does not use, so that a step allocates none */
    cs_situation_t situation;
    cs_status_t status; /* of the last step */
    bool ready;         /* loaded or checked, and not changed since */
    bool stepping;      /* a step is running: only cs_step changes it, and only the thread that uses the machine reads it */
    atomic_bool stop_requested;
    cs_error_detail_t error;
    char* message; /* the text of error, reserved before running */
    size_t message_size;
    cs_report_handler_t report_handler;
    void* report_data;
    bool known;              /* accepted by a check since the last change, even if another check refused it later (T9) */
    cs_recorder_t* recorder; /* the trace, or NULL when it is off (T1) */
} cs_state_machine_t;

/* The message of cs_state_machine_refuse_nested_call. It is a fixed text, so that a refusal inside a step allocates nothing (B18). */
#define CS_STATE_MACHINE_NESTED_CALL_MESSAGE(function) function " was called from inside a step of the same machine, and did nothing"

/**
 * Refuse a call made from inside a step of the same machine: by an action, an evaluation or the report handler. The error
 * is kept for cs_get_error, unless there is already one: the error of the step itself, or an earlier refusal.
 * @param sm The state machine.
 * @param message The message, made with CS_STATE_MACHINE_NESTED_CALL_MESSAGE.
 * @return Whether the call is refused, and must do nothing.
 */
bool cs_state_machine_refuse_nested_call(cs_state_machine_t* sm, const char* message);

/**
 * Find a state by its ID.
 * @param sm The state machine.
 * @param id The ID.
 * @return The state, or NULL when the machine has none with this ID.
 */
cs_state_t* cs_state_machine_find_state(const cs_state_machine_t* sm, int id);

/**
 * Forget the run of a machine: nothing is active any more, and the next step is the first one. The nodes of the stack
 * go back to the spare ones. A stop request is not forgotten (B16).
 * @param sm The state machine.
 */
void cs_state_machine_reset_run(cs_state_machine_t* sm);

/**
 * Remove and free everything a machine contains: states, transitions and the content of the file.
 * @param sm The state machine.
 */
void cs_state_machine_empty(cs_state_machine_t* sm);

#endif /* CS_STATE_MACHINE_H */
