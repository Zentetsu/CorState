/*
 * File: data_type.c
 * Created Date: Wednesday, December 25th 2024, 3:04:43 pm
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

#include "container/data_type.h"

int cs_data_type_isinf_int(int value) { return value == CS_DATA_TYPE_INT_INFINITY; }

cs_eq_func_t cs_data_type_eq_test(const int type) {
    switch (type) {
        case CS_DATA_TYPE_T_INT:
            return cs_data_type_eq_int;
        case CS_DATA_TYPE_T_FLOAT:
            return cs_data_type_eq_float;
        case CS_DATA_TYPE_T_DOUBLE:
            return cs_data_type_eq_double;
        case CS_DATA_TYPE_T_STRING:
            return cs_data_type_eq_string;
        case CS_DATA_TYPE_T_CHAR:
            return cs_data_type_eq_char;
        default:
            return NULL;
    }
}

int cs_data_type_eq_int(const void* a, const void* b) { return (*(int*)a == *(int*)b) ? 1 : 0; }

int cs_data_type_eq_float(const void* a, const void* b) { return (*(float*)a == *(float*)b) ? 1 : 0; }

int cs_data_type_eq_double(const void* a, const void* b) { return (*(double*)a == *(double*)b) ? 1 : 0; }

int cs_data_type_eq_string(const void* a, const void* b) { return (strcmp((char*)a, (char*)b) == 0) ? 1 : 0; }

int cs_data_type_eq_char(const void* a, const void* b) { return (*(char*)a == *(char*)b) ? 1 : 0; }
