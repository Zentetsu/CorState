/*
 * File: support.c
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

#include "support/support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char log_text[1024];
static char path[1024];

void cs_support_clear_log(void) { log_text[0] = '\0'; }

void cs_support_add_to_log(const char* word) {
    size_t length = strlen(log_text);

    snprintf(log_text + length, sizeof(log_text) - length, "%s%s", length > 0 ? " " : "", word);
}

const char* cs_support_get_log(void) { return log_text; }

cs_state_t* cs_support_add_state(cs_state_machine_t* sm, int id, int parent_id, bool is_encapsulating, void (*action)(void)) {
    cs_state_t* state = cs_create_state(id);

    if (state == NULL || cs_add_state(sm, state) != CS_ERR_OK) {
        abort();
    }

    cs_set_st_parent(state, parent_id);
    cs_set_st_encapsulated_module(state, is_encapsulating);
    cs_set_st_action(state, action);

    return state;
}

cs_transition_t* cs_support_add_transition(cs_state_machine_t* sm, int id, int id_in, int id_out, int (*evaluation)(void)) {
    cs_transition_t* transition = cs_create_transition(id);

    if (transition == NULL || cs_add_transition(sm, transition) != CS_ERR_OK) {
        abort();
    }

    cs_set_tr_in_out_id(transition, id_in, id_out);
    cs_set_evaluation(transition, evaluation);

    return transition;
}

const char* cs_support_write_file(const char* text) {
    snprintf(path, sizeof(path), "%s/machine_%ld.json", CS_TEST_OUTPUT_DIR, (long)getpid());
    FILE* file = fopen(path, "w");

    if (file == NULL || fputs(text, file) < 0 || fclose(file) != 0) {
        abort();
    }

    return path;
}
