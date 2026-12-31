/*
 * File: support.h
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#ifndef CS_SUPPORT_H
#define CS_SUPPORT_H

#include "corstate/corstate.h"

/**
 * Empty the log of the calls.
 */
void cs_support_clear_log(void);

/**
 * Add a word to the log, after a space.
 * @param word The word.
 */
void cs_support_add_to_log(const char* word);

/**
 * Get the log.
 * @return The words, separated by one space.
 */
const char* cs_support_get_log(void);

/**
 * Create a state and add it to a machine. The program stops without memory.
 * @param sm The state machine.
 * @param id The ID of the state.
 * @param parent_id The state that contains it, or CS_NO_ID.
 * @param is_encapsulating Whether it contains others.
 * @param action Its action.
 * @return The state, which belongs to the machine.
 */
cs_state_t* cs_support_add_state(cs_state_machine_t* sm, int id, int parent_id, bool is_encapsulating, void (*action)(void));

/**
 * Create a normal transition and add it to a machine. The program stops without memory.
 * @param sm The state machine.
 * @param id The ID of the transition.
 * @param id_in The state it starts at, or CS_INITIAL.
 * @param id_out The state it goes to, or CS_FINAL.
 * @param evaluation Its evaluation.
 * @return The transition, which belongs to the machine.
 */
cs_transition_t* cs_support_add_transition(cs_state_machine_t* sm, int id, int id_in, int id_out, int (*evaluation)(void));

/**
 * Write a file in CS_TEST_OUTPUT_DIR, one for each program. The program stops when it cannot be written.
 * @param text The content of the file.
 * @return The path to the file.
 */
const char* cs_support_write_file(const char* text);

#endif /* CS_SUPPORT_H */
