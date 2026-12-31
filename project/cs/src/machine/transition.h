/*
 * File: transition.h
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

#ifndef CS_TRANSITION_H
#define CS_TRANSITION_H

#include "corstate/corstate.h"

typedef struct cs_transition {
    int id;
    int id_in;
    int id_out;
    int (*evaluation)(void);
    bool interrupt;
    bool owned; /* added to a machine, which frees it */
} cs_transition_t;

/**
 * Call the evaluation of a transition.
 * @param transition The transition.
 * @return The result of the evaluation, any value other than 0 being true (B6), or 0 without evaluation.
 */
int cs_transition_evaluate(const cs_transition_t* transition);

#endif /* CS_TRANSITION_H */
