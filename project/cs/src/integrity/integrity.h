/*
 * File: integrity.h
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

#ifndef CS_INTEGRITY_H
#define CS_INTEGRITY_H

#include "machine/state_machine.h"

/**
 * Check that the IDs are valid and used once, that an encapsulating state is not 0, and that the transitions join
 * states that exist (B14).
 * @param sm The state machine.
 * @return The error code.
 */
cs_err_t cs_integrity_check_ids(cs_state_machine_t* sm);

/**
 * Check the number of initial transitions (B14), and of final ones with strict (D3).
 * @param sm The state machine.
 * @param strict Whether there must be exactly one final transition.
 * @return The error code.
 */
cs_err_t cs_integrity_check_ends(cs_state_machine_t* sm, bool strict);

/**
 * Check that every interrupt starts at an encapsulating state (B14).
 * @param sm The state machine.
 * @return The error code.
 */
cs_err_t cs_integrity_check_interrupts(cs_state_machine_t* sm);

/**
 * Check that every state has an action and every transition an evaluation (B13).
 * @param sm The state machine.
 * @return The error code: CS_ERR_MISSING_FUNCTION, with every state and transition concerned in the message.
 */
cs_err_t cs_integrity_check_functions(cs_state_machine_t* sm);

/**
 * Check that the parents exist, agree with the encapsulating states and form no loop (B14).
 * @param sm The state machine, with its parents given or inferred.
 * @return The error code; the message suggests parent keys when the parents were inferred.
 */
cs_err_t cs_integrity_check_parents(cs_state_machine_t* sm);

/**
 * Check that -X is used with an encapsulating X only, and reached from X, from inside it or from its entry (B14).
 * @param sm The state machine, with its parents given or inferred.
 * @return The error code; the message suggests parent keys when the parents were inferred.
 */
cs_err_t cs_integrity_check_exits(cs_state_machine_t* sm);

/**
 * Reserve all the memory the steps need: one stack node per level of the deepest state, and the longest message of a
 * blocked state (B18).
 * @param sm The state machine, already checked.
 * @return The error code: CS_ERR_NO_MEMORY when it is missing.
 */
cs_err_t cs_integrity_reserve_memory(cs_state_machine_t* sm);

#endif /* CS_INTEGRITY_H */
