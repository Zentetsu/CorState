/*
 * File: dictionary.h
 * Created Date: Friday, December 20th 2024, 2:21:58 pm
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

#ifndef DICTIONARY_H
#define DICTIONARY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "container/genericList.h"

/**
 * Create an empty dictionary.
 * @param dType The type of the data, T_INT to T_DICT, or NO_TYPE.
 * @param kType The type of the keys, T_INT to T_CHAR.
 * @return The dictionary, or NULL without memory.
 */
Dict* createDict(int dType, int kType);

/**
 * Get the number of entries in a dictionary.
 * @param dict The dictionary.
 * @return The number of entries.
 */
int getDictSize(Dict* dict);

/**
 * Add an entry at the end of a dictionary. The entries keep the order in which they are added.
 * @param dict The dictionary.
 * @param data The data. It is not copied.
 * @param key The key, of the type given to createDict. It is not copied.
 * @return Whether it was added; false without memory.
 */
bool addToDict(Dict* dict, void* data, void* key);

/**
 * Remove the entry at an index. Its data is not freed. Nothing happens when the index is outside the dictionary.
 * @param dict The dictionary.
 * @param index The index.
 */
void removeFromDictIndex(Dict* dict, int index);

/**
 * Remove the first entry with a key. Its data is not freed. Nothing happens when no entry has this key.
 * @param dict The dictionary.
 * @param key The key.
 */
void removeFromDictKey(Dict* dict, void* key);

/**
 * Get the data at an index.
 * @param dict The dictionary.
 * @param index The index.
 * @return The data, or NULL when the index is outside the dictionary.
 */
void* getFromDictIndex(Dict* dict, int index);

/**
 * Get the data of the first entry with a key.
 * @param dict The dictionary.
 * @param key The key.
 * @return The data, or NULL when no entry has this key.
 */
void* getFromDictKey(Dict* dict, void* key);

/**
 * Free a dictionary, with the lists and dictionaries it contains. Other data is not freed.
 * @param dict The address of the dictionary pointer, set to NULL. Nothing happens when it is NULL already.
 */
void freeDict(Dict** dict);

/**
 * Print a dictionary on the standard output.
 * @param dict The dictionary.
 * @param end The character printed after it, or NO_CHAR for none.
 */
void printDict(Dict* dict, char end);

#endif /* DICTIONARY_H */
