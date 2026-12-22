/*
 * File: parents.h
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

#ifndef PARENTS_H
#define PARENTS_H

#include "machine/stateMachine.h"

/**
 * Forget the parents that were inferred by an earlier check, and keep those that were given.
 * @param sm The state machine.
 */
void forgetInferredParents(StateMachine* sm);

/**
 * Check whether at least one state of a machine has a parent.
 * @param sm The state machine.
 * @return Whether a state has a parent.
 */
bool hasParents(const StateMachine* sm);

/**
 * Work out the parent of each state by following the transitions from the initial one and from each entry -X (section
 * "File format"). A state that nothing reaches is at the top level. The states placed are kept in a list that grows while it
 * is read, not on the stack: a file may hold any number of them.
 * @param sm The state machine, without any parent, and whose transitions join states that exist.
 * @return The error code: CS_ERR_AMBIGUOUS_PARENT when a state is reached at two levels.
 */
CsError inferParents(StateMachine* sm);

/**
 * Get the advice that ends a message when the refusal may come from the way parents were inferred (B14).
 * @param sm The state machine.
 * @return The end of the message, empty when the parents were given.
 */
const char* getParentAdvice(const StateMachine* sm);

/**
 * Check whether a state is inside another one, at any depth.
 * @param sm The state machine, whose parents form no loop.
 * @param id The ID of the state.
 * @param containerId The ID of the state that may contain it.
 * @return Whether it is inside; false for a state and itself.
 */
bool isInside(const StateMachine* sm, int id, int containerId);

/**
 * Get the number of states that contain a state.
 * @param sm The state machine, whose parents form no loop.
 * @param id The ID of the state.
 * @return The number of states; 0 at the top level.
 */
int getDepth(const StateMachine* sm, int id);

#endif /* PARENTS_H */
