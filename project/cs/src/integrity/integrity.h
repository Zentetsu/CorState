/*
 * File: integrity.h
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

#ifndef INTEGRITY_H
#define INTEGRITY_H

#include "machine/stateMachine.h"

/**
 * Check that the IDs are valid and used once, that an encapsulating state is not 0, and that the transitions join
 * states that exist (B14).
 * @param sm The state machine.
 * @return The error code.
 */
CsError checkIDs(StateMachine* sm);

/**
 * Check the number of initial transitions (B14), and of final ones with strict (D3).
 * @param sm The state machine.
 * @param strict Whether there must be exactly one final transition.
 * @return The error code.
 */
CsError checkEnds(StateMachine* sm, bool strict);

/**
 * Check that every interrupt starts at an encapsulating state (B14).
 * @param sm The state machine.
 * @return The error code.
 */
CsError checkInterrupts(StateMachine* sm);

/**
 * Check that every state has an action and every transition an evaluation (B13).
 * @param sm The state machine.
 * @return The error code: CS_ERR_MISSING_FUNCTION, with every state and transition concerned in the message.
 */
CsError checkFunctions(StateMachine* sm);

/**
 * Check that the parents exist, agree with the encapsulating states and form no loop (B14).
 * @param sm The state machine, with its parents given or inferred.
 * @return The error code; the message suggests parent keys when the parents were inferred.
 */
CsError checkParents(StateMachine* sm);

/**
 * Check that -X is used with an encapsulating X only, and reached from X, from inside it or from its entry (B14).
 * @param sm The state machine, with its parents given or inferred.
 * @return The error code; the message suggests parent keys when the parents were inferred.
 */
CsError checkExits(StateMachine* sm);

/**
 * Reserve all the memory the steps need: one stack node per level of the deepest state, and the longest message of a
 * blocked state (B18).
 * @param sm The state machine, already checked.
 * @return The error code: CS_ERR_NO_MEMORY when it is missing.
 */
CsError reserveMemory(StateMachine* sm);

#endif /* INTEGRITY_H */
