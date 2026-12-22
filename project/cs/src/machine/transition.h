/*
 * File: transition.h
 * Created Date: Friday, December 20th 2024, 2:21:53 pm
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

#ifndef TRANSITION_H
#define TRANSITION_H

#include "corstate/corstate.h"

typedef struct Transition {
    int m_id;
    int m_idIn;
    int m_idOut;
    int (*m_evaluation)(void);
    bool m_interrupt;
    bool m_owned; /* added to a machine, which frees it */
} Transition;

/**
 * Call the evaluation of a transition.
 * @param transition The transition.
 * @return The result of the evaluation, any value other than 0 being true (B6), or 0 without evaluation.
 */
int evaluate(const Transition* transition);

#endif /* TRANSITION_H */
