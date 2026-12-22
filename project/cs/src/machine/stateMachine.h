/*
 * File: stateMachine.h
 * Created Date: Friday, December 20th 2024, 2:21:44 pm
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

#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <stdatomic.h>
#include <stddef.h>

#include "container/dictionary.h"
#include "container/genericList.h"
#include "corstate/corstate.h"
#include "machine/state.h"
#include "machine/transition.h"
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
    bool m_parentsInferred;
    atomic_bool m_stopRequested;
    CsErrorDetail m_error;
    char* m_message; /* the text of m_error, reserved before running */
    size_t m_messageSize;
    CsReportHandler m_reportHandler;
    void* m_reportData;
} StateMachine;

#endif /* STATE_MACHINE_H */
