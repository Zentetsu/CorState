/*
 * File: dataType.h
 * Created Date: Thursday, December 26th 2024, 6:19:44 pm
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

#ifndef DATA_TYPE_H
#define DATA_TYPE_H

#include <limits.h>
#include <stddef.h>
#include <string.h>

#define T_INT 0
#define T_FLOAT 1
#define T_DOUBLE 2
#define T_STRING 3
#define T_CHAR 4
#define T_LIST 10
#define T_DICT 20
#define NO_TYPE -1
#define NO_CHAR 255
#define INT_INFINITY INT_MAX

typedef struct NodeList {
    void* m_data;
    struct NodeList* m_next;
} NodeList;

typedef struct List {
    NodeList* m_head;
    NodeList* m_tail;
    int m_size;
    int m_type;
} List;

typedef struct NodeDict {
    char* m_key;
    void* m_data;
    struct NodeDict* m_next;
} NodeDict;

typedef struct Dict {
    NodeDict* m_head;
    NodeDict* m_tail;
    List* m_keys;
    int m_size;
    int m_dType;
    int m_kType;
} Dict;

/**
 * Check whether an ID stands for "inf" as the start of a transition.
 * @param value The ID.
 * @return 1 if it is INT_INFINITY, 0 otherwise.
 */
int isinfInt(int value);

typedef int (*EqFunc)(const void*, const void*);

/**
 * Get the function that compares two values of a type.
 * @param type The type of the values, T_INT to T_CHAR.
 * @return The comparison function, or NULL for another type.
 */
EqFunc eqTest(const int type);

/**
 * Compare two integers.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int eqInt(const void* a, const void* b);

/**
 * Compare two floats.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int eqFloat(const void* a, const void* b);

/**
 * Compare two doubles.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int eqDouble(const void* a, const void* b);

/**
 * Compare two strings.
 * @param a The first string.
 * @param b The second string.
 * @return 1 if they are equal, 0 otherwise.
 */
int eqString(const void* a, const void* b);

/**
 * Compare two characters.
 * @param a The address of the first value.
 * @param b The address of the second value.
 * @return 1 if they are equal, 0 otherwise.
 */
int eqChar(const void* a, const void* b);

#endif /* DATA_TYPE_H */
