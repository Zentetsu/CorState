/*
 * File: report.c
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

#include "report/report.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define BLOCKED_FORMAT "state %d (%s) is blocked: none of its transitions is possible"
#define NOT_STARTED_MESSAGE "the machine cannot start: its initial transition is not possible"

const cs_error_detail_t* cs_get_error(const cs_state_machine_t* sm) {
    static const cs_error_detail_t no_machine = {CS_ERR_INVALID_ARGUMENT, CS_NO_ID, "no state machine was given"};

    return sm != NULL ? &sm->error : &no_machine;
}

void cs_set_report_handler(cs_state_machine_t* sm, cs_report_handler_t handler, void* user_data) {
    if (sm != NULL) {
        sm->report_handler = handler;
        sm->report_data = user_data;
    }
}

/**
 * Make sure that a message fits in the memory of a machine. Memory is never given back before the machine is freed.
 * @param sm The state machine.
 * @param size The size of the message, with its terminating NUL.
 * @return Whether there was enough memory.
 */
static bool grow_message(cs_state_machine_t* sm, size_t size) {
    if (size <= sm->message_size) {
        return true;
    }

    char* message = (char*)realloc(sm->message, size);

    if (message == NULL) {
        return false;
    }

    sm->message = message;
    sm->message_size = size;

    return true;
}

void cs_report_clear_error(cs_state_machine_t* sm) { cs_report_set_fixed_error(sm, CS_ERR_OK, ""); }

cs_err_t cs_report_set_fixed_error(cs_state_machine_t* sm, cs_err_t code, const char* message) {
    sm->error.code = code;
    sm->error.state_id = CS_NO_ID;
    sm->error.message = message;

    return code;
}

cs_err_t cs_report_set_error(cs_state_machine_t* sm, cs_err_t code, int state_id, const char* format, ...) {
    va_list args;

    va_start(args, format);
    int length = vsnprintf(NULL, 0, format, args);
    va_end(args);

    if (length < 0 || !grow_message(sm, (size_t)length + 1)) {
        cs_report_set_fixed_error(sm, code, "no memory for the message of this error");
    } else {
        va_start(args, format);
        vsnprintf(sm->message, sm->message_size, format, args);
        va_end(args);
        cs_report_set_fixed_error(sm, code, sm->message);
    }

    sm->error.state_id = state_id;

    return code;
}

void cs_report_set_blocked_error(cs_state_machine_t* sm, const cs_state_t* state) {
    if (state == NULL) {
        cs_report_set_fixed_error(sm, CS_ERR_BLOCKED, NOT_STARTED_MESSAGE);
    } else {
        cs_report_set_error(sm, CS_ERR_BLOCKED, state->id, BLOCKED_FORMAT, state->id, cs_state_get_name(state));
    }
}

int cs_report_format_blocked_message(char* text, size_t size, const cs_state_t* state) {
    return state != NULL ? snprintf(text, size, BLOCKED_FORMAT, state->id, cs_state_get_name(state)) : snprintf(text, size, "%s", NOT_STARTED_MESSAGE);
}

bool cs_report_reserve_message(cs_state_machine_t* sm) {
    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        int length = cs_report_format_blocked_message(NULL, 0, (const cs_state_t*)node->data);

        if (length < 0 || !grow_message(sm, (size_t)length + 1)) {
            return false;
        }
    }

    return true;
}

/**
 * Add an event to the trace of a machine, with the only ID that the file gives.
 * @param recorder The trace.
 * @param type The type of the event.
 * @param transition_id The transition of the event, or CS_NO_ID.
 * @param state_id The state of the event, or CS_NO_ID.
 */
static void trace_event(cs_recorder_t* recorder, cs_event_type_t type, int transition_id, int state_id) {
    switch (type) {
        case CS_EVENT_TRANSITION:
            cs_recorder_record_event(recorder, RECORD_TRANSITION, transition_id);
            break;
        case CS_EVENT_STATE_ENTERED:
            cs_recorder_record_event(recorder, RECORD_ENTER, state_id);
            break;
        case CS_EVENT_INNER_FINISHED:
            cs_recorder_record_event(recorder, RECORD_INNER, state_id);
            break;
        case CS_EVENT_END:
            cs_recorder_record_event(recorder, RECORD_END, CS_NO_ID);
            break;
        case CS_EVENT_ERROR:
            cs_recorder_record_event(recorder, RECORD_ERROR, state_id);
            break;
    }
}

void cs_report_event(const cs_state_machine_t* sm, cs_event_type_t type, int transition_id, int state_id) {
    if (sm->recorder != NULL) {
        trace_event(sm->recorder, type, transition_id, state_id);
    }

    if (sm->report_handler != NULL) {
        cs_event_t event = {type, transition_id, state_id};
        sm->report_handler(sm, &event, sm->report_data);
    }
}
