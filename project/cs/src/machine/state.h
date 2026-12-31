/*
 * File: state.h
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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

#ifndef CS_STATE_H
#define CS_STATE_H

#include "corstate/corstate.h"

typedef struct cs_state {
    int id;
    void (*action)(void);
    char encapsulated_module;
    const char* name;
    int parent_id;
    bool parent_inferred; /* worked out by the check, not given */
    bool owned;           /* added to a machine, which frees it */
} cs_state_t;

/**
 * Run the action of a state, if it has one.
 * @param state The state.
 */
void cs_state_run_action(const cs_state_t* state);

/**
 * Get the name of a state for a message.
 * @param state The state.
 * @return The name, or "unnamed" when it has none.
 */
const char* cs_state_get_name(const cs_state_t* state);

#endif /* CS_STATE_H */
