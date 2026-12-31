/*
 * File: public_header.cpp
 * Created Date: Tuesday, December 22nd 2026, 3:37:42 pm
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

#include <string.h>

#include "corstate/corstate.h"

/**
 * Do nothing.
 */
static void rest(void) {}

/**
 * Give an evaluation that is always true.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * Build a machine as a program does, with the public header and the shared library only. It is the C++ twin of
 * public_header.c, compiled with strict warnings as errors.
 * @return 0 on success.
 */
int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("machine");
    cs_state_t* state = cs_create_state(1);
    cs_transition_t* transition = cs_create_transition(0);

    cs_set_st_action(state, rest);
    cs_set_tr_in_out_id(transition, CS_INITIAL, cs_get_st_id(state));
    cs_set_evaluation(transition, always);

    bool failed = cs_add_state(sm, state) != CS_ERR_OK || cs_add_transition(sm, transition) != CS_ERR_OK || strcmp(cs_get_name(sm), "machine") != 0;

    failed = failed || cs_check_state_machine_integrity(sm, false) != CS_ERR_OK || cs_step(sm) != CS_STATUS_RUNNING;
    failed = failed || cs_step(sm) != CS_STATUS_ERROR || cs_get_error(sm)->state_id != cs_get_st_id(state);
    cs_free_state_machine(&sm);

    return failed || sm != nullptr;
}
