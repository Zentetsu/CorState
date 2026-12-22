/*
 * File: report.h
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

#ifndef REPORT_H
#define REPORT_H

#include "machine/stateMachine.h"

/* The compiler checks the arguments against the format, as for printf: `fmt` is the position of the format, `first`
 * the position of the first value. */
#if defined(__GNUC__) || defined(__clang__)
#define REPORT_PRINTF(fmt, first) __attribute__((format(printf, fmt, first)))
#else
#define REPORT_PRINTF(fmt, first)
#endif

/**
 * Forget the last error of a machine.
 * @param sm The state machine.
 */
void clearError(StateMachine* sm);

/**
 * Reserve the memory of the error message, so that an error during a step needs none (B18).
 * @param sm The state machine.
 * @param size The size of the longest message a step can give, with its terminating NUL.
 * @return The error code.
 */
CsError reserveMessage(StateMachine* sm, size_t size);

/**
 * Set the last error of a machine. The message is never cut: the memory grows when what is reserved is too small, which
 * does not happen during a step.
 * @param sm The state machine.
 * @param code The error code.
 * @param stateId The state the error is about, or CS_NO_ID.
 * @param format The message, formatted as printf does.
 * @return The error code given, so that a caller can return it at once.
 */
CsError setError(StateMachine* sm, CsError code, int stateId, const char* format, ...) REPORT_PRINTF(4, 5);

/**
 * Give an event to the report handler of a machine, if it has one (B17).
 * @param sm The state machine.
 * @param type The type of the event.
 * @param transitionId The transition of the event, or CS_NO_ID.
 * @param stateId The state of the event, or CS_NO_ID.
 */
void reportEvent(const StateMachine* sm, CsEventType type, int transitionId, int stateId);

#endif /* REPORT_H */
