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

/* The functions named by test_1.json, found by their names. */

/**
 * Action of the state s0.
 */
void fa11(void) {}

/**
 * Action of the state s1.
 */
void fa12(void) {}

/**
 * Evaluation of the transition in.
 * @return 1, always true.
 */
int ft11(void) { return 1; }

/**
 * Evaluation of the transition out.
 * @return 1, always true.
 */
int ft12(void) { return 1; }

/**
 * Evaluation of the transition t0.
 * @return 1, always true.
 */
int ft13(void) { return 1; }
