/*
 * File: dictionary.c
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

#include "container/dictionary.h"

/**
 * Find the first entry with a key, compared with the type of the keys.
 * @param dict The dictionary.
 * @param key The key.
 * @return The index of the entry, or -1 when no entry has this key.
 */
static int find_key(const cs_dict_t* dict, const void* key) {
    cs_eq_func_t eqfct = cs_data_type_eq_test(dict->k_type);
    int index = 0;

    if (eqfct == NULL) {
        return -1;
    }

    for (const cs_node_dict_t* node = dict->head; node != NULL; node = node->next) {
        if (eqfct(node->key, key)) {
            return index;
        }

        index++;
    }

    return -1;
}

cs_dict_t* cs_dictionary_create(int d_type, int k_type) {
    cs_dict_t* dict = (cs_dict_t*)malloc(sizeof(cs_dict_t));

    if (dict == NULL) {
        return NULL;
    }

    dict->keys = cs_generic_list_create(k_type);

    if (dict->keys == NULL) {
        free(dict);

        return NULL;
    }

    dict->head = NULL;
    dict->tail = NULL;
    dict->size = 0;
    dict->d_type = d_type;
    dict->k_type = k_type;

    return dict;
}

int cs_dictionary_get_size(cs_dict_t* dict) { return dict->size; }

bool cs_dictionary_add(cs_dict_t* dict, void* data, void* key) {
    cs_node_dict_t* node = (cs_node_dict_t*)malloc(sizeof(cs_node_dict_t));

    if (node == NULL) {
        return false;
    }

    if (!cs_generic_list_add(dict->keys, key)) {
        free(node);

        return false;
    }

    node->data = data;
    node->key = key;
    node->next = NULL;

    if (dict->head == NULL) {
        dict->head = node;
        dict->tail = node;
    } else {
        dict->tail->next = node;
        dict->tail = node;
    }

    dict->size++;

    return true;
}

void cs_dictionary_remove_by_index(cs_dict_t* dict, int index) {
    if (index < 0 || index >= dict->size) {
        return;
    }

    cs_node_dict_t* node = dict->head;
    cs_node_dict_t* prev = NULL;

    for (int i = 0; i < index; i++) {
        prev = node;
        node = node->next;
    }

    if (prev == NULL) {
        dict->head = node->next;
    } else {
        prev->next = node->next;
    }

    if (dict->tail == node) {
        dict->tail = prev;
    }

    cs_generic_list_remove_by_index(dict->keys, index);

    free(node);
    dict->size--;
}

void cs_dictionary_remove_by_key(cs_dict_t* dict, void* key) {
    int index = find_key(dict, key);

    if (index != -1) {
        cs_dictionary_remove_by_index(dict, index);
    }
}

void* cs_dictionary_get_by_index(cs_dict_t* dict, int index) {
    if (index < 0 || index >= dict->size) {
        return NULL;
    }

    cs_node_dict_t* node = dict->head;

    for (int i = 0; i < index; i++) {
        node = node->next;
    }

    return node->data;
}

void* cs_dictionary_get_by_key(cs_dict_t* dict, void* key) { return cs_dictionary_get_by_index(dict, find_key(dict, key)); }

void cs_dictionary_free(cs_dict_t** dict) {
    if (*dict == NULL) {
        return;
    }

    cs_node_dict_t* node = (*dict)->head;

    while (node != NULL) {
        cs_node_dict_t* temp = node;
        node = node->next;

        switch ((*dict)->d_type) {
            case CS_DATA_TYPE_T_LIST:
                cs_generic_list_free((cs_list_t**)&temp->data);
                break;
            case CS_DATA_TYPE_T_DICT:
                cs_dictionary_free((cs_dict_t**)&temp->data);
                break;
            default:
                break;
        }

        free(temp);
    }

    cs_generic_list_free(&(*dict)->keys);
    free(*dict);

    *dict = NULL;
}

void cs_dictionary_print(cs_dict_t* dict, char end) {
    cs_node_dict_t* node = dict->head;

    printf("{");
    while (node != NULL) {
        switch (dict->k_type) {
            case CS_DATA_TYPE_T_INT:
                printf("%d: ", *(int*)node->key);
                break;
            case CS_DATA_TYPE_T_FLOAT:
                printf("%f: ", *(float*)node->key);
                break;
            case CS_DATA_TYPE_T_DOUBLE:
                printf("%f: ", *(double*)node->key);
                break;
            case CS_DATA_TYPE_T_STRING:
                printf("%s: ", (char*)node->key);
                break;
            case CS_DATA_TYPE_T_CHAR:
                printf("%c: ", *(char*)node->key);
                break;
            default:
                break;
        }

        switch (dict->d_type) {
            case CS_DATA_TYPE_T_INT:
                printf("%d", *(int*)node->data);
                break;
            case CS_DATA_TYPE_T_FLOAT:
                printf("%f", *(float*)node->data);
                break;
            case CS_DATA_TYPE_T_DOUBLE:
                printf("%f", *(double*)node->data);
                break;
            case CS_DATA_TYPE_T_STRING:
                printf("%s", (char*)node->data);
                break;
            case CS_DATA_TYPE_T_CHAR:
                printf("%c", *(char*)node->data);
                break;
            case CS_DATA_TYPE_T_LIST:
                cs_generic_list_print(node->data, (char)CS_DATA_TYPE_NO_CHAR);
                break;
            case CS_DATA_TYPE_T_DICT:
                cs_dictionary_print(node->data, (char)CS_DATA_TYPE_NO_CHAR);
                break;
            default:
                break;
        }

        node = node->next;

        if (node != NULL) {
            printf(", ");
        }
    }

    if (end != (char)CS_DATA_TYPE_NO_CHAR) {
        printf("}%c", end);
    } else {
        printf("}");
    }
}
