/*
 * File: test_1.c
 * Created Date: Wednesday, December 25th 2024, 6:17:37 pm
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

#include "corstate/corstate.h"

/* The functions named by test_1.json. */

/**
 * Action of the state s0.
 */
CS_ACTION(fa11) {}

/**
 * Action of the state s1.
 */
CS_ACTION(fa12) {}

/**
 * Evaluation of the transition in.
 * @return 1, always true.
 */
CS_EVALUATION(ft11) { return 1; }

/**
 * Evaluation of the transition out.
 * @return 1, always true.
 */
CS_EVALUATION(ft12) { return 1; }

/**
 * Evaluation of the transition t0.
 * @return 1, always true.
 */
CS_EVALUATION(ft13) { return 1; }
