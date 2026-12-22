/*
 * File: genericList.c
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

#include "container/genericList.h"

List* createList(int type) {
    List* list = (List*)malloc(sizeof(List));

    if (list == NULL) {
        return NULL;
    }

    list->m_head = NULL;
    list->m_tail = NULL;
    list->m_size = 0;
    list->m_type = type;

    return list;
}

int getListSize(List* list) { return list->m_size; }

void addToList(List* list, void* data) {
    NodeList* node = (NodeList*)malloc(sizeof(NodeList));

    if (node == NULL) {
        return;
    }

    node->m_data = data;
    node->m_next = NULL;

    if (list->m_head == NULL) {
        list->m_head = node;
        list->m_tail = node;
    } else {
        list->m_tail->m_next = node;
        list->m_tail = node;
    }

    list->m_size++;
}

void insertToList(List* list, void* data, int index) {
    if (index > list->m_size) {
        return;
    }

    NodeList* node = (NodeList*)malloc(sizeof(NodeList));

    if (node == NULL) {
        return;
    }

    node->m_data = data;

    if (index == 0) {
        node->m_next = list->m_head;
        list->m_head = node;
        list->m_size++;

        return;
    }

    NodeList* temp = list->m_head;

    for (int i = 0; i < index - 1; i++) {
        temp = temp->m_next;
    }

    node->m_next = temp->m_next;
    temp->m_next = node;

    list->m_size++;
}

void removeFromListIndex(List* list, int index) {
    if (index >= list->m_size) {
        return;
    }

    NodeList* node = list->m_head;

    if (index == 0) {
        list->m_head = node->m_next;
        free(node);
        list->m_size--;

        return;
    }

    for (int i = 0; i < index - 1; i++) {
        node = node->m_next;
    }

    NodeList* temp = node->m_next;
    node->m_next = temp->m_next;
    free(temp);

    list->m_size--;
}

void removeFromListData(List* list, void* data, int type) {
    NodeList* node = list->m_head;

    EqFunc eqfct = eqTest(type);

    if (eqfct(node->m_data, data)) {
        list->m_head = node->m_next;
        free(node);
        list->m_size--;

        return;
    }

    while (node->m_next != NULL) {
        if (eqfct(node->m_data, data)) {
            NodeList* temp = node->m_next;
            node->m_next = temp->m_next;
            free(temp);

            list->m_size--;

            return;
        }

        node = node->m_next;
    }
}

void* popFromList(List* list) {
    if (list->m_size == 0) {
        return NULL;
    }

    NodeList* node = list->m_head;
    void* data = node->m_data;

    list->m_head = node->m_next;
    free(node);
    list->m_size--;

    return data;
}

void* getFromList(List* list, int index) {
    if (index >= list->m_size) {
        return NULL;
    }

    NodeList* node = list->m_head;

    for (int i = 0; i < index; i++) {
        node = node->m_next;
    }

    return node->m_data;
}

char inList(List* list, void* data) {
    NodeList* node = list->m_head;

    while (node != NULL) {
        switch (list->m_type) {
            case T_INT:
                if (*(int*)node->m_data == *(int*)data) {
                    return 1;
                }
                break;
            case T_FLOAT:
                if (*(float*)node->m_data == *(float*)data) {
                    return 1;
                }
                break;
            case T_DOUBLE:
                if (*(double*)node->m_data == *(double*)data) {
                    return 1;
                }
                break;
            case T_STRING:
                if (strcmp((char*)node->m_data, (char*)data) == 0) {
                    return 1;
                }
                break;
            case T_CHAR:
                if (*(char*)node->m_data == *(char*)data) {
                    return 1;
                }
                break;
            default:
                return 0;
                break;
        }

        node = node->m_next;
    }

    return 0;
}

void freeList(List** list) {
    NodeList* node = (*list)->m_head;

    while (node != NULL) {
        NodeList* temp = node;
        node = node->m_next;

        switch ((*list)->m_type) {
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

    free(*list);
    *list = NULL;
}

void printList(List* list, char end) {
    NodeList* node = list->m_head;

    printf("[");
    while (node != NULL) {
        switch (list->m_type) {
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
            case T_DICT:
                printDict(node->m_data, (char)NO_CHAR);
                break;
            case T_LIST:
                printList(node->m_data, (char)NO_CHAR);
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
        printf("]%c", end);
    } else {
        printf("]");
    }
}

bool pushFromSpare(List* list, List* spare, void* data) { return false; }

void popToSpare(List* list, List* spare) {}
