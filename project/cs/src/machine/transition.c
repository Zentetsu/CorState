/*
 * File: transition.c
 * Created Date: Friday, December 20th 2024, 2:21:53 pm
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

#include "machine/transition.h"

#include <stdlib.h>

cs_transition_t* cs_create_transition(int id) {
    cs_transition_t* tr = (cs_transition_t*)malloc(sizeof(cs_transition_t));

    if (tr == NULL) {
        return NULL;
    }

    tr->id = id;
    tr->id_in = -1;
    tr->id_out = -1;
    tr->evaluation = NULL;
    tr->interrupt = false;
    tr->owned = false;

    return tr;
}

int cs_get_tr_id(const cs_transition_t* transition) { return transition != NULL ? transition->id : CS_NO_ID; }

void cs_set_tr_in_out_id(cs_transition_t* transition, int id_in, int id_out) {
    if (transition != NULL) {
        transition->id_in = id_in;
        transition->id_out = id_out;
    }
}

void cs_get_tr_in_out_id(const cs_transition_t* transition, int* id_in, int* id_out) {
    if (transition != NULL && id_in != NULL) {
        *id_in = transition->id_in;
    }

    if (transition != NULL && id_out != NULL) {
        *id_out = transition->id_out;
    }
}

void cs_set_tr_interrupt(cs_transition_t* transition, bool interrupt) {
    if (transition != NULL) {
        transition->interrupt = interrupt;
    }
}

void cs_set_evaluation(cs_transition_t* transition, int (*evaluation)(void)) {
    if (transition != NULL) {
        transition->evaluation = evaluation;
    }
}

int cs_transition_evaluate(const cs_transition_t* transition) {
    if (transition->evaluation != NULL) {
        return transition->evaluation();
    }

    return 0;
}

void cs_free_transition(cs_transition_t** transition) {
    if (transition != NULL && *transition != NULL && !(*transition)->owned) {
        free(*transition);
        *transition = NULL;
    }
}
