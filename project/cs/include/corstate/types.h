/*
 * File: types.h
 * Created Date: Tuesday, December 22nd 2026, 3:35:20 pm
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

#ifndef CS_TYPES_H
#define CS_TYPES_H

#include <limits.h>

#include "corstate/error.h"

/* Opaque: defined only inside the library. */
typedef struct State State;
typedef struct Transition Transition;
typedef struct StateMachine StateMachine;

#define CS_MAX_ID 2147483646   /* the largest ID of a state or a transition (B14) */
#define CS_INITIAL INT_MAX     /* start of the initial transition: "inf" as id_in in a file */
#define CS_FINAL (-CS_INITIAL) /* finish of a final transition: "inf" as id_out in a file */
#define CS_NO_ID (-1)          /* no state, no parent or no transition */

/* What a step gives back (B2). */
typedef enum CsStatus { CS_STATUS_RUNNING, CS_STATUS_FINISHED, CS_STATUS_ERROR } CsStatus;

/* The last error of a machine (D1, B13, B14). m_code is CS_ERR_OK and m_message is "" when there is none. m_stateId is
 * the blocked state with CS_ERR_BLOCKED, or CS_NO_ID when no state was active (false initial transition). */
typedef struct CsErrorDetail {
    CsError m_code;
    int m_stateId;
    const char* m_message;
} CsErrorDetail;

/* What a machine reports while it runs (B17). */
typedef enum CsEventType {
    CS_EVENT_TRANSITION,     /* m_transitionId is taken, from the state m_stateId (CS_NO_ID for the initial one) */
    CS_EVENT_STATE_ENTERED,  /* m_stateId is entered, its action runs next unless a stop is requested */
    CS_EVENT_INNER_FINISHED, /* the inner machine of m_stateId reached its exit */
    CS_EVENT_END,            /* the machine is finished, by a final transition or by a stop request */
    CS_EVENT_ERROR           /* the machine is blocked in m_stateId; csGetError gives the detail */
} CsEventType;

/* One report. An ID that has no meaning for the type is CS_NO_ID. */
typedef struct CsEvent {
    CsEventType m_type;
    int m_transitionId;
    int m_stateId;
} CsEvent;

/* Receives each report, during the step and in its thread. The event is valid during the call only. */
typedef void (*CsReportHandler)(const StateMachine* sm, const CsEvent* event, void* userData);

#endif /* CS_TYPES_H */
