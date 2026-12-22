/*
 * File: report.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

const CsErrorDetail* csGetError(const StateMachine* sm) {
    static const CsErrorDetail noMachine = {CS_ERR_INVALID_ARGUMENT, CS_NO_ID, "no state machine was given"};

    return sm != NULL ? &sm->m_error : &noMachine;
}

void csSetReportHandler(StateMachine* sm, CsReportHandler handler, void* userData) {
    if (sm != NULL) {
        sm->m_reportHandler = handler;
        sm->m_reportData = userData;
    }
}

/**
 * Make sure that a message fits in the memory of a machine. Memory is never given back before the machine is freed.
 * @param sm The state machine.
 * @param size The size of the message, with its terminating NUL.
 * @return Whether there was enough memory.
 */
static bool growMessage(StateMachine* sm, size_t size) {
    if (size <= sm->m_messageSize) {
        return true;
    }

    char* message = (char*)realloc(sm->m_message, size);

    if (message == NULL) {
        return false;
    }

    sm->m_message = message;
    sm->m_messageSize = size;

    return true;
}

void clearError(StateMachine* sm) { setFixedError(sm, CS_ERR_OK, ""); }

CsError setFixedError(StateMachine* sm, CsError code, const char* message) {
    sm->m_error.m_code = code;
    sm->m_error.m_stateId = CS_NO_ID;
    sm->m_error.m_message = message;

    return code;
}

CsError setError(StateMachine* sm, CsError code, int stateId, const char* format, ...) {
    va_list args;

    va_start(args, format);
    int length = vsnprintf(NULL, 0, format, args);
    va_end(args);

    if (length < 0 || !growMessage(sm, (size_t)length + 1)) {
        setFixedError(sm, code, "no memory for the message of this error");
    } else {
        va_start(args, format);
        vsnprintf(sm->m_message, sm->m_messageSize, format, args);
        va_end(args);
        setFixedError(sm, code, sm->m_message);
    }

    sm->m_error.m_stateId = stateId;

    return code;
}

void setBlockedError(StateMachine* sm, const State* state) {
    if (state == NULL) {
        setFixedError(sm, CS_ERR_BLOCKED, "the machine cannot start: its initial transition is not possible");
    } else {
        setError(sm, CS_ERR_BLOCKED, state->m_id, BLOCKED_FORMAT, state->m_id, getStateName(state));
    }
}

bool reserveMessage(StateMachine* sm) {
    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        const State* state = (const State*)node->m_data;
        int length = snprintf(NULL, 0, BLOCKED_FORMAT, state->m_id, getStateName(state));

        if (length < 0 || !growMessage(sm, (size_t)length + 1)) {
            return false;
        }
    }

    return true;
}

void reportEvent(const StateMachine* sm, CsEventType type, int transitionId, int stateId) {
    if (sm->m_reportHandler != NULL) {
        CsEvent event = {type, transitionId, stateId};
        sm->m_reportHandler(sm, &event, sm->m_reportData);
    }
}
