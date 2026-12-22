/*
 * File: support.h
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#ifndef SUPPORT_H
#define SUPPORT_H

#include "corstate/corstate.h"

/**
 * Empty the log of the calls.
 */
void clearLog(void);

/**
 * Add a word to the log, after a space.
 * @param word The word.
 */
void addToLog(const char* word);

/**
 * Get the log.
 * @return The words, separated by one space.
 */
const char* getLog(void);

/**
 * Create a state and add it to a machine. The program stops without memory.
 * @param sm The state machine.
 * @param id The ID of the state.
 * @param parentId The state that contains it, or CS_NO_ID.
 * @param isEncapsulating Whether it contains others.
 * @param action Its action.
 * @return The state, which belongs to the machine.
 */
State* addState(StateMachine* sm, int id, int parentId, bool isEncapsulating, void (*action)(void));

/**
 * Create a normal transition and add it to a machine. The program stops without memory.
 * @param sm The state machine.
 * @param id The ID of the transition.
 * @param idIn The state it starts at, or CS_INITIAL.
 * @param idOut The state it goes to, or CS_FINAL.
 * @param evaluation Its evaluation.
 * @return The transition, which belongs to the machine.
 */
Transition* addTransition(StateMachine* sm, int id, int idIn, int idOut, int (*evaluation)(void));

/**
 * Write a file in CS_TEST_OUTPUT_DIR, one for each program. The program stops when it cannot be written.
 * @param text The content of the file.
 * @return The path to the file.
 */
const char* writeFile(const char* text);

#endif /* SUPPORT_H */
