/*
 * File: engine.h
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

#ifndef ENGINE_H
#define ENGINE_H

#include "machine/stateMachine.h"

/**
 * Call the evaluations of the candidate transitions, in the exact order of a step, until one is true (B4 to B7, D2). A
 * stop request ends the search before the next call (B16).
 * @param sm The state machine.
 * @return The transition to take, or NULL when none is possible.
 */
const Transition* selectTransition(StateMachine* sm);

/**
 * Take a transition: leave and enter the levels it crosses, and run the actions of the states entered (B7 to B12). A
 * stop request ends the machine before the next action (B16).
 * @param sm The state machine.
 * @param transition The transition.
 * @return CS_STATUS_RUNNING, or CS_STATUS_FINISHED after a final transition or a stop request.
 */
CsStatus takeTransition(StateMachine* sm, const Transition* transition);

/**
 * Make a state the innermost active one, report it, and run its action (B3), unless a stop was requested meanwhile (B16).
 * @param sm The state machine.
 * @param state The state.
 */
void enterState(StateMachine* sm, const State* state);

#endif /* ENGINE_H */
