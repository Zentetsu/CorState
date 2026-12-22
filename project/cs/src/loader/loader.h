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

/* How the functions that a file names are found: by dlsym for csLoadJSONFile, and without looking for them in the tool that
 * creates them (B20). Each gives CS_ERR_OK, CS_ERR_MISSING_FUNCTION or CS_ERR_NO_MEMORY. */
typedef struct FunctionFinder {
    CsError (*m_findAction)(const char* name, void (**action)(void));
    CsError (*m_findEvaluation)(const char* name, int (**evaluation)(void));
} FunctionFinder;

/**
 * Load a machine from a file and check it: what csLoadJSONFile does, with a chosen way to find the functions.
 * @param sm The state machine, empty.
 * @param filename The path to the JSON file.
 * @param strict Whether there must be exactly one final transition.
 * @param finder How to find the functions.
 * @return The error code. On an error the machine is left empty.
 */
CsError loadMachine(StateMachine* sm, const char* filename, bool strict, const FunctionFinder* finder);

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
 * @param finder How to find the functions.
 * @return The error code: CS_ERR_MISSING_FUNCTION, with every missing name in the message.
 */
CsError initSMByTFF(StateMachine* sm, const FunctionFinder* finder);

/**
 * Initialize a state from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param state The state.
 * @param parsedState The description of the state; its key is the name of the state.
 * @param missing The names of the actions that were not found, completed when this one is not.
 * @param finder How to find the functions.
 * @return The error code.
 */
CsError initStByTFF(StateMachine* sm, State* state, const cJSON* parsedState, List* missing, const FunctionFinder* finder);

/**
 * Initialize a transition from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param transition The transition.
 * @param parsedTransition The description of the transition.
 * @param missing The names of the evaluations that were not found, completed when this one is not.
 * @param finder How to find the functions.
 * @return The error code.
 */
CsError initTrByTFF(StateMachine* sm, Transition* transition, const cJSON* parsedTransition, List* missing, const FunctionFinder* finder);

#endif /* LOADER_H */
