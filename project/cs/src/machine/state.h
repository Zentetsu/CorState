/*
 * File: state.h
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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
 * Copyright (c) 2024 Zentetsu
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

#ifndef STATE_H
#define STATE_H

#include "corstate/corstate.h"

typedef struct State {
    int m_id;
    void (*m_action)(void);
    char m_encapsulatedModule;
    const char* m_name;
    int m_parentId;
    bool m_parentInferred; /* worked out by the check, not given */
    bool m_owned;          /* added to a machine, which frees it */
} State;

/**
 * Run the action of a state, if it has one.
 * @param state The state.
 */
void runAction(const State* state);

/**
 * Get the name of a state for a message.
 * @param state The state.
 * @return The name, or "unnamed" when it has none.
 */
const char* getStateName(const State* state);

#endif /* STATE_H */
