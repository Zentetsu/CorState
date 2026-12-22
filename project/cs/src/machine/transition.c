/*
 * File: transition.c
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

#include "machine/transition.h"

#include <stdlib.h>

Transition* csCreateTransition(int id) {
    Transition* tr = (Transition*)malloc(sizeof(Transition));

    if (tr == NULL) {
        return NULL;
    }

    tr->m_id = id;
    tr->m_idIn = -1;
    tr->m_idOut = -1;
    tr->m_evaluation = NULL;
    tr->m_interrupt = false;
    tr->m_owned = false;

    return tr;
}

int csGetTrID(const Transition* transition) { return transition != NULL ? transition->m_id : CS_NO_ID; }

void csSetTrInOutID(Transition* transition, int idIn, int idOut) {
    if (transition != NULL) {
        transition->m_idIn = idIn;
        transition->m_idOut = idOut;
    }
}

void csGetTrInOutID(const Transition* transition, int* idIn, int* idOut) {
    if (transition != NULL && idIn != NULL) {
        *idIn = transition->m_idIn;
    }

    if (transition != NULL && idOut != NULL) {
        *idOut = transition->m_idOut;
    }
}

void csSetTrInterrupt(Transition* transition, bool interrupt) {
    if (transition != NULL) {
        transition->m_interrupt = interrupt;
    }
}

void csSetEvaluation(Transition* transition, int (*evaluation)(void)) {
    if (transition != NULL) {
        transition->m_evaluation = evaluation;
    }
}

int evaluate(const Transition* transition) {
    if (transition->m_evaluation != NULL) {
        return transition->m_evaluation();
    }

    return 0;
}

void csFreeTransition(Transition** transition) {
    if (transition != NULL && *transition != NULL && !(*transition)->m_owned) {
        free(*transition);
        *transition = NULL;
    }
}
