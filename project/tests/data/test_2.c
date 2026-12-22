/*
 * File: test_2.c
 * Created Date: Wednesday, December 25th 2024, 6:17:43 pm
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

/* The functions named by test_2.json, found by their names. */

static int enteredS0 = 0;
static int enteredS2 = 0;

/**
 * Action of the state s0.
 */
void fa20(void) { enteredS0 = 1; }

/**
 * Action of the state s1.
 */
void fa21(void) {}

/**
 * Action of the state s2.
 */
void fa22(void) { enteredS2 = 1; }

/**
 * Action of the state s3.
 */
void fa23(void) {}

/**
 * Action of the state s4.
 */
void fa24(void) {}

/**
 * Action of the state s5.
 */
void fa25(void) {}

/**
 * Evaluation of the transition in.
 * @return 1, always true.
 */
int ft20(void) { return 1; }

/**
 * Evaluation of the transition t0, true once s0 was entered.
 * @return Whether that state was entered.
 */
int ft21(void) { return enteredS0; }

/**
 * Evaluation of the transition t1.
 * @return 1, always true.
 */
int ft22(void) { return 1; }

/**
 * Evaluation of the transition t2, true once s2 was entered.
 * @return Whether that state was entered.
 */
int ft23(void) { return enteredS2; }

/**
 * Evaluation of the transition t3.
 * @return 0, never true.
 */
int ft24(void) { return 0; }

/**
 * Evaluation of the transition t4.
 * @return 0, never true.
 */
int ft25(void) { return 0; }

/**
 * Evaluation of the transition out.
 * @return 1, always true.
 */
int ft26(void) { return 1; }

/**
 * Evaluation of the transition t7.
 * @return 1, always true.
 */
int ft27(void) { return 1; }

/**
 * Evaluation of the transition t8.
 * @return 1, always true.
 */
int ft28(void) { return 1; }
