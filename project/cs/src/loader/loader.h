/*
 * File: loader.h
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

#ifndef CS_LOADER_H
#define CS_LOADER_H

#include "machine/state_machine.h"

/* How the functions that a file names are found: by dlsym for cs_load_json_file, and without looking for them in the tool that
 * creates them (B20). Each gives CS_ERR_OK, CS_ERR_MISSING_FUNCTION or CS_ERR_NO_MEMORY. */
typedef struct {
    cs_err_t (*find_action)(const char* name, void (**action)(void));
    cs_err_t (*find_evaluation)(const char* name, int (**evaluation)(void));
} cs_function_finder_t;

/**
 * Load a machine from a file and check it: what cs_load_json_file does, with a chosen way to find the functions.
 * @param sm The state machine, empty.
 * @param filename The path to the JSON file.
 * @param strict Whether there must be exactly one final transition.
 * @param finder How to find the functions.
 * @return The error code. On an error the machine is left empty.
 */
cs_err_t cs_loader_load_machine(cs_state_machine_t* sm, const char* filename, bool strict, const cs_function_finder_t* finder);

/**
 * Read a JSON file into data, which keeps it for the names of the states. The file is opened for reading only (B20).
 * @param sm The state machine.
 * @param filename The path to the JSON file.
 * @return The error code.
 */
cs_err_t cs_loader_read_json_file(cs_state_machine_t* sm, const char* filename);

/**
 * Add the states and the transitions of data to a machine, in file order. It goes on after a missing function, to
 * list them all (B13).
 * @param sm The state machine.
 * @param finder How to find the functions.
 * @return The error code: CS_ERR_MISSING_FUNCTION, with every missing name in the message.
 */
cs_err_t cs_loader_init_sm_by_tff(cs_state_machine_t* sm, const cs_function_finder_t* finder);

/**
 * Initialize a state from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param state The state.
 * @param parsed_state The description of the state; its key is the name of the state.
 * @param missing The names of the actions that were not found, completed when this one is not.
 * @param finder How to find the functions.
 * @return The error code.
 */
cs_err_t cs_loader_init_st_by_tff(cs_state_machine_t* sm, cs_state_t* state, const cJSON* parsed_state, cs_list_t* missing, const cs_function_finder_t* finder);

/**
 * Initialize a transition from its description in a file.
 * @param sm The state machine, which receives the errors.
 * @param transition The transition.
 * @param parsed_transition The description of the transition.
 * @param missing The names of the evaluations that were not found, completed when this one is not.
 * @param finder How to find the functions.
 * @return The error code.
 */
cs_err_t cs_loader_init_tr_by_tff(cs_state_machine_t* sm, cs_transition_t* transition, const cJSON* parsed_transition, cs_list_t* missing, const cs_function_finder_t* finder);

#endif /* CS_LOADER_H */
