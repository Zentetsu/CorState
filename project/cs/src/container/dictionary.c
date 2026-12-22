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

/**
 * Find the first entry with a key, compared with the type of the keys.
 * @param dict The dictionary.
 * @param key The key.
 * @return The index of the entry, or -1 when no entry has this key.
 */
static int findKey(const Dict* dict, const void* key) {
    EqFunc eqfct = eqTest(dict->m_kType);
    int index = 0;

    if (eqfct == NULL) {
        return -1;
    }

    for (const NodeDict* node = dict->m_head; node != NULL; node = node->m_next) {
        if (eqfct(node->m_key, key)) {
            return index;
        }

        index++;
    }

    return -1;
}

Dict* createDict(int dType, int kType) {
    Dict* dict = (Dict*)malloc(sizeof(Dict));

    if (dict == NULL) {
        return NULL;
    }

    dict->m_keys = createList(kType);

    if (dict->m_keys == NULL) {
        free(dict);

        return NULL;
    }

    dict->m_head = NULL;
    dict->m_tail = NULL;
    dict->m_size = 0;
    dict->m_dType = dType;
    dict->m_kType = kType;

    return dict;
}

int getDictSize(Dict* dict) { return dict->m_size; }

bool addToDict(Dict* dict, void* data, void* key) {
    NodeDict* node = (NodeDict*)malloc(sizeof(NodeDict));

    if (node == NULL) {
        return false;
    }

    if (!addToList(dict->m_keys, key)) {
        free(node);

        return false;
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

    return true;
}

void removeFromDictIndex(Dict* dict, int index) {
    if (index < 0 || index >= dict->m_size) {
        return;
    }

    NodeDict* node = dict->m_head;
    NodeDict* prev = NULL;

    for (int i = 0; i < index; i++) {
        prev = node;
        node = node->m_next;
    }

    if (prev == NULL) {
        dict->m_head = node->m_next;
    } else {
        prev->m_next = node->m_next;
    }

    if (dict->m_tail == node) {
        dict->m_tail = prev;
    }

    removeFromListIndex(dict->m_keys, index);

    free(node);
    dict->m_size--;
}

void removeFromDictKey(Dict* dict, void* key) {
    int index = findKey(dict, key);

    if (index != -1) {
        removeFromDictIndex(dict, index);
    }
}

void* getFromDictIndex(Dict* dict, int index) {
    if (index < 0 || index >= dict->m_size) {
        return NULL;
    }

    NodeDict* node = dict->m_head;

    for (int i = 0; i < index; i++) {
        node = node->m_next;
    }

    return node->m_data;
}

void* getFromDictKey(Dict* dict, void* key) { return getFromDictIndex(dict, findKey(dict, key)); }

void freeDict(Dict** dict) {
    if (*dict == NULL) {
        return;
    }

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
