/*
 * File: variable.h
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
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

#ifndef CS_VARIABLE_H
#define CS_VARIABLE_H

#include <stdbool.h>

#include "vendor/cjson/cJSON.h"

/* How a variable of a machine is written. */
typedef struct {
    const char* type;
    char* value;         /* to free */
    const char* include; /* the header that the type needs, or NULL */
} cs_variable_code_t;

/**
 * Find how to write a variable from its value: bool, int, double, or a text, const char* in C and std::string in C++. Only the
 * value of a number counts: 1.0 is an int. A whole number that does not fit in an int is not made a double, which could change
 * its value.
 * @param variable The value.
 * @param is_cpp Whether it is for C++, or for C.
 * @param code Receives how to write it, unchanged when there is a problem.
 * @return Why its type cannot be chosen, or NULL.
 */
const char* csg_variable_describe(const cJSON* variable, bool is_cpp, cs_variable_code_t* code);

#endif /* CS_VARIABLE_H */
