/*
 * File: parents.h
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

#ifndef CS_PARENTS_H
#define CS_PARENTS_H

#include "machine/state_machine.h"

/**
 * Forget the parents that were inferred by an earlier check, and keep those that were given.
 * @param sm The state machine.
 */
void cs_parents_forget_inferred(cs_state_machine_t* sm);

/**
 * Check whether at least one state of a machine has a parent.
 * @param sm The state machine.
 * @return Whether a state has a parent.
 */
bool cs_parents_has_parents(const cs_state_machine_t* sm);

/**
 * Work out the parent of each state by following the transitions from the initial one and from each entry -X (section
 * "File format"). A state that nothing reaches is at the top level. The states placed are kept in a list that grows while it
 * is read, not on the stack: a file may hold any number of them.
 * @param sm The state machine, without any parent, and whose transitions join states that exist.
 * @return The error code: CS_ERR_AMBIGUOUS_PARENT when a state is reached at two levels.
 */
cs_err_t cs_parents_infer(cs_state_machine_t* sm);

/**
 * Get the advice that ends a message when the refusal may come from the way parents were inferred (B14).
 * @param sm The state machine.
 * @return The end of the message, empty when the parents were given.
 */
const char* cs_parents_get_parent_advice(const cs_state_machine_t* sm);

/**
 * Check whether a state is inside another one, at any depth.
 * @param sm The state machine, whose parents form no loop.
 * @param id The ID of the state.
 * @param container_id The ID of the state that may contain it.
 * @return Whether it is inside; false for a state and itself.
 */
bool cs_parents_is_inside(const cs_state_machine_t* sm, int id, int container_id);

/**
 * Get the number of states that contain a state.
 * @param sm The state machine, whose parents form no loop.
 * @param id The ID of the state.
 * @return The number of states; 0 at the top level.
 */
int cs_parents_get_depth(const cs_state_machine_t* sm, int id);

#endif /* CS_PARENTS_H */
