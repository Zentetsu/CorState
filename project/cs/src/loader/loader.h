/*
 * File: loader.h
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

#ifndef LOADER_H
#define LOADER_H

#include "machine/stateMachine.h"

/**
 * Read a JSON file into m_data, which keeps it for the names of the states. The file is opened for reading only (B20).
 * @param sm The state machine.
 * @param filename The path to the JSON file.
 * @return The error code.
 */
CsError readJSONFile(StateMachine* sm, const char* filename);

/**
 * Add the states and the transitions of m_data to a machine, in file order. It goes on after a missing function, to
 * list them all (B13).
 * @param sm The state machine.
 * @return The error code: CS_ERR_MISSING_FUNCTION, with every missing name in the message.
 */
CsError initSMByTFF(StateMachine* sm);

/**
 * Initialize a state from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param state The state.
 * @param parsedState The description of the state; its key is the name of the state.
 * @param missing The names of the functions that were not found, completed when the action is one of them.
 * @return The error code.
 */
CsError initStByTFF(StateMachine* sm, State* state, const cJSON* parsedState, List* missing);

/**
 * Initialize a transition from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param transition The transition.
 * @param parsedTransition The description of the transition.
 * @param missing The names of the functions that were not found, completed when the evaluation is one of them.
 * @return The error code.
 */
CsError initTrByTFF(StateMachine* sm, Transition* transition, const cJSON* parsedTransition, List* missing);

#endif /* LOADER_H */
