/*
 * File: check_answer.c
 * Created Date: Tuesday, December 22nd 2026, 5:08:14 pm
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
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

#include "corstate/corstate.h"

/* How the name of the machine starts when its labels are the ones of this system. */
#ifdef __APPLE__
#define HOST_MACHINE "macos_"
#else
#define HOST_MACHINE "linux_"
#endif

/**
 * Check how the name of the machine starts. The folders do not count.
 * @param start The start.
 * @return Whether it starts so.
 */
static bool is_machine(const char* start) { return strncmp(strrchr(CS_TEST_MACHINE, '/') + 1, start, strlen(start)) == 0; }

/**
 * Compare what cs_generate --check says of a machine, from the source of its functions, with what cs_load_json_file
 * does when these functions are compiled in this program. The name of the machine tells the answer expected of both.
 * @param argc The number of arguments.
 * @param argv The arguments; the name of the program tells which functions it contains.
 * @return 0 when both agree and are right.
 */
int main(int argc, char* argv[]) {
    int status = system("\"" CS_TOOL_PATH "\" --check \"" CS_TEST_MACHINE "\"");
    int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    bool is_right = is_machine("right_") || is_machine("extern_c_") || is_machine(HOST_MACHINE);
    cs_state_machine_t* sm = cs_create_state_machine("answer");
    cs_err_t error = cs_load_json_file(sm, CS_TEST_MACHINE, false);

    printf("%s: --check gives %d, cs_load_json_file gives 0x%x: %s\n", argc > 0 ? argv[0] : "", code, (unsigned)error, cs_get_error(sm)->message);
    cs_free_state_machine(&sm);

    return code == (is_right ? 0 : 1) && error == (is_right ? CS_ERR_OK : CS_ERR_MISSING_FUNCTION) ? 0 : 1;
}
