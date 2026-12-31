/*
 * File: test_2.c
 * Created Date: Wednesday, December 25th 2024, 6:17:43 pm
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

#include "corstate/corstate.h"

/* The functions named by test_2.json. */

static int entered_s0 = 0;
static int entered_s2 = 0;

/**
 * Action of the state s0.
 */
CS_ACTION(fa20) { entered_s0 = 1; }

/**
 * Action of the state s1.
 */
CS_ACTION(fa21) {}

/**
 * Action of the state s2.
 */
CS_ACTION(fa22) { entered_s2 = 1; }

/**
 * Action of the state s3.
 */
CS_ACTION(fa23) {}

/**
 * Action of the state s4.
 */
CS_ACTION(fa24) {}

/**
 * Action of the state s5.
 */
CS_ACTION(fa25) {}

/**
 * Evaluation of the transition in.
 * @return 1, always true.
 */
CS_EVALUATION(ft20) { return 1; }

/**
 * Evaluation of the transition t0, true once s0 was entered.
 * @return Whether that state was entered.
 */
CS_EVALUATION(ft21) { return entered_s0; }

/**
 * Evaluation of the transition t1.
 * @return 1, always true.
 */
CS_EVALUATION(ft22) { return 1; }

/**
 * Evaluation of the transition t2, true once s2 was entered.
 * @return Whether that state was entered.
 */
CS_EVALUATION(ft23) { return entered_s2; }

/**
 * Evaluation of the transition t3.
 * @return 0, never true.
 */
CS_EVALUATION(ft24) { return 0; }

/**
 * Evaluation of the transition t4.
 * @return 0, never true.
 */
CS_EVALUATION(ft25) { return 0; }

/**
 * Evaluation of the transition out.
 * @return 1, always true.
 */
CS_EVALUATION(ft26) { return 1; }

/**
 * Evaluation of the transition t7.
 * @return 1, always true.
 */
CS_EVALUATION(ft27) { return 1; }

/**
 * Evaluation of the transition t8.
 * @return 1, always true.
 */
CS_EVALUATION(ft28) { return 1; }
