/*
 * File: generic_list.h
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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

#ifndef CS_GENERIC_LIST_H
#define CS_GENERIC_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "container/data_type.h"
#include "container/dictionary.h"

/**
 * Create an empty list.
 * @param type The type of the data, CS_DATA_TYPE_T_INT to CS_DATA_TYPE_T_DICT, or CS_DATA_TYPE_NO_TYPE.
 * @return The list, or NULL without memory.
 */
cs_list_t* cs_generic_list_create(int type);

/**
 * Get the number of data in a list.
 * @param list The list.
 * @return The number of data.
 */
int cs_generic_list_get_size(cs_list_t* list);

/**
 * Add data at the end of a list.
 * @param list The list.
 * @param data The data. It is not copied.
 * @return Whether it was added; false without memory.
 */
bool cs_generic_list_add(cs_list_t* list, void* data);

/**
 * Insert data into a list.
 * @param list The list.
 * @param data The data. It is not copied.
 * @param index The index the data will have, from 0 to the size of the list.
 * @return Whether it was inserted; false when the index is outside the list, or without memory.
 */
bool cs_generic_list_insert(cs_list_t* list, void* data, int index);

/**
 * Remove the data at an index. Nothing happens when the index is outside the list.
 * @param list The list.
 * @param index The index.
 */
void cs_generic_list_remove_by_index(cs_list_t* list, int index);

/**
 * Remove the first data equal to a value. Nothing happens when there is none.
 * @param list The list.
 * @param data The value.
 * @param type The type used to compare them, CS_DATA_TYPE_T_INT to CS_DATA_TYPE_T_CHAR.
 */
void cs_generic_list_remove_by_data(cs_list_t* list, void* data, int type);

/**
 * Remove the last data of a list, the one cs_generic_list_add put there last.
 * @param list The list.
 * @return The data, or NULL when the list is empty.
 */
void* cs_generic_list_pop_last(cs_list_t* list);

/**
 * Get the data at an index.
 * @param list The list.
 * @param index The index.
 * @return The data, or NULL when the index is outside the list.
 */
void* cs_generic_list_get(cs_list_t* list, int index);

/**
 * Check whether a list contains a value.
 * @param list The list.
 * @param data The value, compared with the type of the list.
 * @return 1 if the list contains it, 0 otherwise.
 */
char cs_generic_list_contains(cs_list_t* list, void* data);

/**
 * Free a list, with the lists and dictionaries it contains. Other data is not freed.
 * @param list The address of the list pointer, set to NULL. Nothing happens when it is NULL already.
 */
void cs_generic_list_free(cs_list_t** list);

/**
 * Print a list on the standard output.
 * @param list The list.
 * @param end The character printed after it, or CS_DATA_TYPE_NO_CHAR for none.
 */
void cs_generic_list_print(cs_list_t* list, char end);

/**
 * Add data at the end of a list without allocating memory, with a node taken from another list (B18).
 * @param list The list.
 * @param spare The list of the nodes that are not used.
 * @param data The data. It is not copied.
 * @return Whether a node was left.
 */
bool cs_generic_list_push_from_spare(cs_list_t* list, cs_list_t* spare, void* data);

/**
 * Remove the last data of a list without freeing memory, and give its node to another list (B18).
 * @param list The list.
 * @param spare The list of the nodes that are not used.
 */
void cs_generic_list_pop_last_to_spare(cs_list_t* list, cs_list_t* spare);

#endif /* CS_GENERIC_LIST_H */
