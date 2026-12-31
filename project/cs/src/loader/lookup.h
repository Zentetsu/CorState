/*
 * File: lookup.h
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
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

#ifndef CS_LOOKUP_H
#define CS_LOOKUP_H

#include "corstate/error.h"

/**
 * Find an action with dlsym, among the exported functions of the program and of its libraries. Its symbol is the one that
 * CS_ACTION gives it: CS_ACTION_PREFIX, then the name (B13).
 * @param name The name of the function, as in the file.
 * @param action The address of the function, unchanged when it is not found.
 * @return CS_ERR_OK, CS_ERR_MISSING_FUNCTION or CS_ERR_NO_MEMORY.
 */
cs_err_t cs_lookup_find_action(const char* name, void (**action)(void));

/**
 * Find an evaluation with dlsym, among the exported functions of the program and of its libraries. Its symbol is the one that
 * CS_EVALUATION gives it: CS_EVALUATION_PREFIX, then the name (B13).
 * @param name The name of the function, as in the file.
 * @param evaluation The address of the function, unchanged when it is not found.
 * @return CS_ERR_OK, CS_ERR_MISSING_FUNCTION or CS_ERR_NO_MEMORY.
 */
cs_err_t cs_lookup_find_evaluation(const char* name, int (**evaluation)(void));

#endif /* CS_LOOKUP_H */
