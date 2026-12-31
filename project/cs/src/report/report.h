/*
 * File: report.h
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

#ifndef CS_REPORT_H
#define CS_REPORT_H

#include "machine/state_machine.h"

/* The compiler checks the arguments against the format, as for printf: `fmt` is the position of the format, `first`
 * the position of the first value. */
#if defined(__GNUC__) || defined(__clang__)
#define CS_REPORT_PRINTF(fmt, first) __attribute__((format(printf, fmt, first)))
#else
#define CS_REPORT_PRINTF(fmt, first)
#endif

/**
 * Forget the last error of a machine.
 * @param sm The state machine.
 */
void cs_report_clear_error(cs_state_machine_t* sm);

/**
 * Set the last error of a machine. The message is never cut: the memory grows when what is reserved is too small.
 * Without memory, the message only says so.
 * @param sm The state machine.
 * @param code The error code.
 * @param state_id The state the error is about, or CS_NO_ID.
 * @param format The message, formatted as printf does. It must not use the last message.
 * @return The error code given, so that a caller can return it at once.
 */
cs_err_t cs_report_set_error(cs_state_machine_t* sm, cs_err_t code, int state_id, const char* format, ...) CS_REPORT_PRINTF(4, 5);

/**
 * Set the last error of a machine with a text that is not formatted, which never needs memory.
 * @param sm The state machine.
 * @param code The error code.
 * @param message The message, a text that is never freed.
 * @return The error code given, so that a caller can return it at once.
 */
cs_err_t cs_report_set_fixed_error(cs_state_machine_t* sm, cs_err_t code, const char* message);

/**
 * Set the error of a machine blocked in a state (D1). It needs no memory after cs_report_reserve_message (B18).
 * @param sm The state machine.
 * @param state The blocked state, or NULL when the initial transition is false.
 */
void cs_report_set_blocked_error(cs_state_machine_t* sm, const cs_state_t* state);

/**
 * Write the message of a machine blocked in a state, as snprintf does.
 * @param text Receives the message, or NULL to know its length only.
 * @param size The size of the text.
 * @param state The blocked state, or NULL when the initial transition is false.
 * @return The length of the whole message, or a negative number.
 */
int cs_report_format_blocked_message(char* text, size_t size, const cs_state_t* state);

/**
 * Reserve the memory of the longest message that cs_report_set_blocked_error can write for the states of a machine (B18).
 * @param sm The state machine.
 * @return Whether there was enough memory.
 */
bool cs_report_reserve_message(cs_state_machine_t* sm);

/**
 * Give an event to the report handler of a machine, if it has one (B17), and to its trace, if it is on (T3).
 * @param sm The state machine.
 * @param type The type of the event.
 * @param transition_id The transition of the event, or CS_NO_ID.
 * @param state_id The state of the event, or CS_NO_ID.
 */
void cs_report_event(const cs_state_machine_t* sm, cs_event_type_t type, int transition_id, int state_id);

#endif /* CS_REPORT_H */
