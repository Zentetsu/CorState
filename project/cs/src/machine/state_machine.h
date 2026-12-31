/*
 * File: stateMachine.h
 * Created Date: Friday, December 20th 2024, 2:21:44 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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

#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <stdatomic.h>
#include <stddef.h>

#include "container/dictionary.h"
#include "container/genericList.h"
#include "corstate/corstate.h"
#include "machine/state.h"
#include "machine/transition.h"
#include "trace/recorder.h"
#include "vendor/cjson/cJSON.h"

/* Where the innermost active state is, when it is encapsulating ("Exact order of a step"). It is running when it is
 * active without being the innermost one. */
typedef enum Situation {
    SITUATION_NONE,    /* not encapsulating, or nothing is active */
    SITUATION_ENTERED, /* nothing inside has started */
    SITUATION_DONE     /* its inner machine reached its exit */
} Situation;

typedef struct StateMachine {
    char* m_name;
    Dict* m_states;
    Dict* m_transitions;
    List* m_statesStack; /* the ID of every active state, outermost first; the last one is the innermost */
    cJSON* m_data;
    List* m_spareStack; /* the nodes m_statesStack does not use, so that a step allocates none */
    Situation m_situation;
    CsStatus m_status; /* of the last step */
    bool m_ready;      /* loaded or checked, and not changed since */
    bool m_stepping;   /* a step is running: only csStep changes it, and only the thread that uses the machine reads it */
    atomic_bool m_stopRequested;
    CsErrorDetail m_error;
    char* m_message; /* the text of m_error, reserved before running */
    size_t m_messageSize;
    CsReportHandler m_reportHandler;
    void* m_reportData;
    bool m_known;         /* accepted by a check since the last change, even if another check refused it later (T9) */
    Recorder* m_recorder; /* the trace, or NULL when it is off (T1) */
} StateMachine;

/* The message of refuseNestedCall. It is a fixed text, so that a refusal inside a step allocates nothing (B18). */
#define NESTED_CALL_MESSAGE(function) function " was called from inside a step of the same machine, and did nothing"

/**
 * Refuse a call made from inside a step of the same machine: by an action, an evaluation or the report handler. The error
 * is kept for csGetError, unless there is already one: the error of the step itself, or an earlier refusal.
 * @param sm The state machine.
 * @param message The message, made with NESTED_CALL_MESSAGE.
 * @return Whether the call is refused, and must do nothing.
 */
bool refuseNestedCall(StateMachine* sm, const char* message);

/**
 * Find a state by its ID.
 * @param sm The state machine.
 * @param id The ID.
 * @return The state, or NULL when the machine has none with this ID.
 */
State* findState(const StateMachine* sm, int id);

/**
 * Forget the run of a machine: nothing is active any more, and the next step is the first one. The nodes of the stack
 * go back to the spare ones. A stop request is not forgotten (B16).
 * @param sm The state machine.
 */
void resetRun(StateMachine* sm);

/**
 * Remove and free everything a machine contains: states, transitions and the content of the file.
 * @param sm The state machine.
 */
void emptyStateMachine(StateMachine* sm);

#endif /* STATE_MACHINE_H */
