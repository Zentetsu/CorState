/*
 * File: generic_list.c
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

#include "container/generic_list.h"

/**
 * Get the node that comes before an index.
 * @param list The list.
 * @param index The index, inside the list.
 * @return The node, or NULL for the first index.
 */
static cs_node_list_t* get_node_before(const cs_list_t* list, int index) {
    cs_node_list_t* node = NULL;

    for (int i = 0; i < index; i++) {
        node = node == NULL ? list->head : node->next;
    }

    return node;
}

/**
 * Put a node at the end of a list.
 * @param list The list.
 * @param node The node, in no list.
 */
static void append_node(cs_list_t* list, cs_node_list_t* node) {
    node->next = NULL;

    if (list->head == NULL) {
        list->head = node;
    } else {
        list->tail->next = node;
    }

    list->tail = node;
    list->size++;
}

/**
 * Take a node out of a list, without freeing it.
 * @param list The list, not empty.
 * @param prev The node before the one to take, or NULL to take the first one.
 * @return The node taken.
 */
static cs_node_list_t* take_node_after(cs_list_t* list, cs_node_list_t* prev) {
    cs_node_list_t* node = prev == NULL ? list->head : prev->next;

    if (prev == NULL) {
        list->head = node->next;
    } else {
        prev->next = node->next;
    }

    if (list->tail == node) {
        list->tail = prev;
    }

    list->size--;

    return node;
}

cs_list_t* cs_generic_list_create(int type) {
    cs_list_t* list = (cs_list_t*)malloc(sizeof(cs_list_t));

    if (list == NULL) {
        return NULL;
    }

    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
    list->type = type;

    return list;
}

int cs_generic_list_get_size(cs_list_t* list) { return list->size; }

bool cs_generic_list_add(cs_list_t* list, void* data) {
    cs_node_list_t* node = (cs_node_list_t*)malloc(sizeof(cs_node_list_t));

    if (node == NULL) {
        return false;
    }

    node->data = data;
    append_node(list, node);

    return true;
}

bool cs_generic_list_insert(cs_list_t* list, void* data, int index) {
    if (index < 0 || index > list->size) {
        return false;
    }

    if (index == list->size) {
        return cs_generic_list_add(list, data);
    }

    cs_node_list_t* node = (cs_node_list_t*)malloc(sizeof(cs_node_list_t));

    if (node == NULL) {
        return false;
    }

    cs_node_list_t* prev = get_node_before(list, index);

    node->data = data;

    if (prev == NULL) {
        node->next = list->head;
        list->head = node;
    } else {
        node->next = prev->next;
        prev->next = node;
    }

    list->size++;

    return true;
}

void cs_generic_list_remove_by_index(cs_list_t* list, int index) {
    if (index < 0 || index >= list->size) {
        return;
    }

    free(take_node_after(list, get_node_before(list, index)));
}

void cs_generic_list_remove_by_data(cs_list_t* list, void* data, int type) {
    cs_eq_func_t eqfct = cs_data_type_eq_test(type);
    cs_node_list_t* prev = NULL;

    if (eqfct == NULL) {
        return;
    }

    for (cs_node_list_t* node = list->head; node != NULL; node = node->next) {
        if (eqfct(node->data, data)) {
            free(take_node_after(list, prev));

            return;
        }

        prev = node;
    }
}

void* cs_generic_list_pop_last(cs_list_t* list) {
    if (list->size == 0) {
        return NULL;
    }

    cs_node_list_t* node = take_node_after(list, get_node_before(list, list->size - 1));
    void* data = node->data;

    free(node);

    return data;
}

void* cs_generic_list_get(cs_list_t* list, int index) {
    if (index < 0 || index >= list->size) {
        return NULL;
    }

    cs_node_list_t* node = list->head;

    for (int i = 0; i < index; i++) {
        node = node->next;
    }

    return node->data;
}

char cs_generic_list_contains(cs_list_t* list, void* data) {
    cs_node_list_t* node = list->head;

    while (node != NULL) {
        switch (list->type) {
            case CS_DATA_TYPE_T_INT:
                if (*(int*)node->data == *(int*)data) {
                    return 1;
                }
                break;
            case CS_DATA_TYPE_T_FLOAT:
                if (*(float*)node->data == *(float*)data) {
                    return 1;
                }
                break;
            case CS_DATA_TYPE_T_DOUBLE:
                if (*(double*)node->data == *(double*)data) {
                    return 1;
                }
                break;
            case CS_DATA_TYPE_T_STRING:
                if (strcmp((char*)node->data, (char*)data) == 0) {
                    return 1;
                }
                break;
            case CS_DATA_TYPE_T_CHAR:
                if (*(char*)node->data == *(char*)data) {
                    return 1;
                }
                break;
            default:
                return 0;
                break;
        }

        node = node->next;
    }

    return 0;
}

void cs_generic_list_free(cs_list_t** list) {
    if (*list == NULL) {
        return;
    }

    cs_node_list_t* node = (*list)->head;

    while (node != NULL) {
        cs_node_list_t* temp = node;
        node = node->next;

        switch ((*list)->type) {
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

    free(*list);
    *list = NULL;
}

void cs_generic_list_print(cs_list_t* list, char end) {
    cs_node_list_t* node = list->head;

    printf("[");
    while (node != NULL) {
        switch (list->type) {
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
            case CS_DATA_TYPE_T_DICT:
                cs_dictionary_print(node->data, (char)CS_DATA_TYPE_NO_CHAR);
                break;
            case CS_DATA_TYPE_T_LIST:
                cs_generic_list_print(node->data, (char)CS_DATA_TYPE_NO_CHAR);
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
        printf("]%c", end);
    } else {
        printf("]");
    }
}

bool cs_generic_list_push_from_spare(cs_list_t* list, cs_list_t* spare, void* data) {
    if (spare->size == 0) {
        return false;
    }

    cs_node_list_t* node = take_node_after(spare, NULL);

    node->data = data;
    append_node(list, node);

    return true;
}

void cs_generic_list_pop_last_to_spare(cs_list_t* list, cs_list_t* spare) {
    if (list->size == 0) {
        return;
    }

    cs_node_list_t* node = take_node_after(list, get_node_before(list, list->size - 1));

    node->data = NULL;
    append_node(spare, node);
}
