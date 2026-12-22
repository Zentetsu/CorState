/*
 * File: publicHeader.cpp
 * Created Date: Tuesday, December 22nd 2026, 3:37:42 pm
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
 * publicHeader.c, compiled with strict warnings as errors.
 * @return 0 on success.
 */
int main(void) {
    StateMachine* sm = csCreateStateMachine("machine");
    State* state = csCreateState(1);
    Transition* transition = csCreateTransition(0);

    csSetStAction(state, rest);
    csSetTrInOutID(transition, CS_INITIAL, csGetStID(state));
    csSetEvaluation(transition, always);

    bool failed = csAddState(sm, state) != CS_ERR_OK || csAddTransition(sm, transition) != CS_ERR_OK || strcmp(csGetName(sm), "machine") != 0;

    failed = failed || csCheckStateMachineIntegrity(sm, false) != CS_ERR_OK || csStep(sm) != CS_STATUS_RUNNING;
    failed = failed || csStep(sm) != CS_STATUS_ERROR || csGetError(sm)->m_stateId != csGetStID(state);
    csFreeStateMachine(&sm);

    return failed || sm != nullptr;
}
