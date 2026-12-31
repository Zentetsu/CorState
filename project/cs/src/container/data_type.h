/*
 * File: data_type.h
 * Created Date: Thursday, December 26th 2024, 6:19:44 pm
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

#ifndef CS_DATA_TYPE_H
#define CS_DATA_TYPE_H

#include <limits.h>
#include <stddef.h>
#include <string.h>

#define CS_DATA_TYPE_T_INT 0
#define CS_DATA_TYPE_T_FLOAT 1
#define CS_DATA_TYPE_T_DOUBLE 2
#define CS_DATA_TYPE_T_STRING 3
#define CS_DATA_TYPE_T_CHAR 4
#define CS_DATA_TYPE_T_LIST 10
#define CS_DATA_TYPE_T_DICT 20
#define CS_DATA_TYPE_NO_TYPE -1
#define CS_DATA_TYPE_NO_CHAR 255
#define CS_DATA_TYPE_INT_INFINITY INT_MAX

typedef struct cs_node_list {
    void* data;
    struct cs_node_list* next;
} cs_node_list_t;

typedef struct {
    cs_node_list_t* head;
    cs_node_list_t* tail;
    int size;
    int type;
} cs_list_t;

typedef struct cs_node_dict {
    char* key;
    void* data;
    struct cs_node_dict* next;
} cs_node_dict_t;

typedef struct {
    cs_node_dict_t* head;
    cs_node_dict_t* tail;
    cs_list_t* keys;
    int size;
    int d_type;
    int k_type;
} cs_dict_t;

/**
 * Check whether an ID stands for "inf" as the start of a transition.
 * @param value The ID.
 * @return 1 if it is CS_DATA_TYPE_INT_INFINITY, 0 otherwise.
 */
int cs_data_type_isinf_int(int value);

typedef int (*cs_eq_func_t)(const void*, const void*);

/**
 * Get the function that compares two values of a type.
 * @param type The type of the values, CS_DATA_TYPE_T_INT to CS_DATA_TYPE_T_CHAR.
 * @return The comparison function, or NULL for another type.
 */
cs_eq_func_t cs_data_type_eq_test(const int type);

/**
 * Compare two integers.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int cs_data_type_eq_int(const void* a, const void* b);

/**
 * Compare two floats.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int cs_data_type_eq_float(const void* a, const void* b);

/**
 * Compare two doubles.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int cs_data_type_eq_double(const void* a, const void* b);

/**
 * Compare two strings.
 * @param a The first string.
 * @param b The second string.
 * @return 1 if they are equal, 0 otherwise.
 */
int cs_data_type_eq_string(const void* a, const void* b);

/**
 * Compare two characters.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int cs_data_type_eq_char(const void* a, const void* b);

#endif /* CS_DATA_TYPE_H */
