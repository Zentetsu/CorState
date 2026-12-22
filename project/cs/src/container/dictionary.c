/*
 * File: dictionary.c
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

#include "container/dictionary.h"

Dict* createDict(int dType, int kType) {
    Dict* dict = (Dict*)malloc(sizeof(Dict));

    if (dict == NULL) {
        return NULL;
    }

    dict->m_head = NULL;
    dict->m_tail = NULL;
    dict->m_keys = createList(kType);
    dict->m_size = 0;
    dict->m_dType = dType;
    dict->m_kType = kType;

    return dict;
}

int getDictSize(Dict* dict) { return dict->m_size; }

void addToDict(Dict* dict, void* data, void* key) {
    NodeDict* node = (NodeDict*)malloc(sizeof(NodeDict));

    if (node == NULL) {
        return;
    }

    node->m_data = data;
    node->m_key = key;
    node->m_next = NULL;

    if (dict->m_head == NULL) {
        dict->m_head = node;
        dict->m_tail = node;
    } else {
        dict->m_tail->m_next = node;
        dict->m_tail = node;
    }

    dict->m_size++;

    addToList(dict->m_keys, key);
}

void removeFromDictIndex(Dict* dict, int index) {
    NodeDict* node = dict->m_head;
    NodeDict* prev = NULL;

    for (int i = 0; i < index; i++) {
        if (node == NULL) {
            return;
        }

        prev = node;
        node = node->m_next;
    }

    if (prev == NULL) {
        dict->m_head = node->m_next;
    } else {
        prev->m_next = node->m_next;
    }

    removeFromListData(dict->m_keys, node->m_key, dict->m_kType);

    free(node);
    dict->m_size--;
}

void removeFromDictKey(Dict* dict, void* key) {
    NodeDict* node = dict->m_head;
    NodeDict* prev = NULL;

    while (node != NULL) {
        if (strcmp(node->m_key, key) == 0) {
            if (prev == NULL) {
                dict->m_head = node->m_next;
            } else {
                prev->m_next = node->m_next;
            }

            removeFromListData(dict->m_keys, key, dict->m_kType);

            free(node);
            dict->m_size--;

            return;
        }

        prev = node;
        node = node->m_next;
    }
}

void* getFromDictIndex(Dict* dict, int index) {
    NodeDict* node = dict->m_head;

    for (int i = 0; i < index; i++) {
        if (node == NULL) {
            return NULL;
        }

        node = node->m_next;
    }

    return node->m_data;
}

void* getFromDictKey(Dict* dict, void* key) {
    NodeDict* node = dict->m_head;

    while (node != NULL) {
        if (strcmp(node->m_key, key) == 0) {
            return node->m_data;
        }

        node = node->m_next;
    }

    return NULL;
}

void freeDict(Dict** dict) {
    NodeDict* node = (*dict)->m_head;

    while (node != NULL) {
        NodeDict* temp = node;
        node = node->m_next;

        switch ((*dict)->m_dType) {
            case T_LIST:
                freeList((List**)&temp->m_data);
                break;
            case T_DICT:
                freeDict((Dict**)&temp->m_data);
                break;
            default:
                break;
        }

        free(temp);
    }

    freeList(&(*dict)->m_keys);
    free(*dict);

    *dict = NULL;
}

void printDict(Dict* dict, char end) {
    NodeDict* node = dict->m_head;

    printf("{");
    while (node != NULL) {
        switch (dict->m_kType) {
            case T_INT:
                printf("%d: ", *(int*)node->m_key);
                break;
            case T_FLOAT:
                printf("%f: ", *(float*)node->m_key);
                break;
            case T_DOUBLE:
                printf("%f: ", *(double*)node->m_key);
                break;
            case T_STRING:
                printf("%s: ", (char*)node->m_key);
                break;
            case T_CHAR:
                printf("%c: ", *(char*)node->m_key);
                break;
            default:
                break;
        }

        switch (dict->m_dType) {
            case T_INT:
                printf("%d", *(int*)node->m_data);
                break;
            case T_FLOAT:
                printf("%f", *(float*)node->m_data);
                break;
            case T_DOUBLE:
                printf("%f", *(double*)node->m_data);
                break;
            case T_STRING:
                printf("%s", (char*)node->m_data);
                break;
            case T_CHAR:
                printf("%c", *(char*)node->m_data);
                break;
            case T_LIST:
                printList(node->m_data, (char)NO_CHAR);
                break;
            case T_DICT:
                printDict(node->m_data, (char)NO_CHAR);
                break;
            default:
                break;
        }

        node = node->m_next;

        if (node != NULL) {
            printf(", ");
        }
    }

    if (end != (char)NO_CHAR) {
        printf("}%c", end);
    } else {
        printf("}");
    }
}
