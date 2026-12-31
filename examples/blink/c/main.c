/*
 * File: main.c
 * Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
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

#include <corstate/corstate.h>
#include <stdio.h>

/**
 * Run the machine of blink.json, and save its trace.
 * @return 0, or 1 when something went wrong.
 */
int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("blink");
    int exit_code = 0;

    if (cs_load_json_file(sm, "blink.json", false) != CS_ERR_OK) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
        cs_free_state_machine(&sm);
        return 1;
    }

    if (cs_start_trace(sm, 10000, true) != CS_ERR_OK) {
        fprintf(stderr, "no memory for the trace\n");
        exit_code = 1;
    }

    if (cs_start(sm) == CS_STATUS_ERROR) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
        exit_code = 1;
    }

    if (cs_save_trace(sm, "blink.trace.jsonl") != CS_ERR_OK) {
        fprintf(stderr, "blink.trace.jsonl was not saved\n");
        exit_code = 1;
    }

    cs_free_state_machine(&sm);

    return exit_code;
}
