/*
 * File: loadGenerated.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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

#include <stdio.h>

#include "corstate/corstate.h"

/**
 * Load a machine whose functions were all created by generateStateMachine and compiled in this program. Untouched, they block
 * the machine at once, since every evaluation is false (D1).
 * @return 0 on success.
 */
int main(void) {
    StateMachine* sm = csCreateStateMachine("generated");
    CsError error = csLoadJSONFile(sm, CS_TEST_MACHINE, false);
    bool isRight = error == CS_ERR_OK && csStart(sm) == CS_STATUS_ERROR && csGetError(sm)->m_code == CS_ERR_BLOCKED;

    printf("loading: 0x%x, then: %s\n", (unsigned)error, csGetError(sm)->m_message);
    csFreeStateMachine(&sm);

    return isRight ? 0 : 1;
}
