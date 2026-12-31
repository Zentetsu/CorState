/*
 * File: load_generated.c
 * Created Date: Tuesday, December 22nd 2026, 4:47:17 pm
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

#include <stdio.h>

#include "corstate/corstate.h"

/**
 * Load a machine whose functions were all created by cs_generate and compiled in this program. Untouched, they block
 * the machine at once, since every evaluation is false (D1).
 * @return 0 on success.
 */
int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("generated");
    cs_err_t error = cs_load_json_file(sm, CS_TEST_MACHINE, false);
    bool is_right = error == CS_ERR_OK && cs_start(sm) == CS_STATUS_ERROR && cs_get_error(sm)->code == CS_ERR_BLOCKED;

    printf("loading: 0x%x, then: %s\n", (unsigned)error, cs_get_error(sm)->message);
    cs_free_state_machine(&sm);

    return is_right ? 0 : 1;
}
