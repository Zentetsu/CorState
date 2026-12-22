/*
 * File: content.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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
 * Copyright (c) 2026 Zentetsu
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

#include "loader/content.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "container/genericList.h"

/* Held while cJSON reads a text. */
static pthread_mutex_t parserLock = PTHREAD_MUTEX_INITIALIZER;

bool readContent(FILE* file, char** text, size_t* size) {
    size_t capacity = 4096;
    size_t length = 1;
    *text = (char*)malloc(capacity);
    *size = 0;

    while (*text != NULL && length > 0) {
        length = fread(*text + *size, 1, capacity - *size - 1, file);
        *size += length;

        if (*size == capacity - 1) {
            capacity *= 2;
            char* larger = (char*)realloc(*text, capacity);

            if (larger == NULL) {
                free(*text);
            }

            *text = larger;
        }
    }

    if (*text != NULL) {
        (*text)[*size] = '\0';
    }

    return *text != NULL;
}

/**
 * Get the length of the first character of a text in UTF-8, as RFC 3629 defines it: neither longer than needed, nor half of a
 * pair of UTF-16, nor above U+10FFFF.
 * @param text The text.
 * @param size The number of bytes left, 1 at least.
 * @return The number of bytes, or 0 when they are not UTF-8.
 */
static size_t getCharacterLength(const unsigned char* text, size_t size) {
    unsigned char first = text[0];
    size_t length = 0;

    if (first < 0x80) {
        return 1;
    }

    if (first >= 0xC2 && first <= 0xDF) {
        length = 2;
    } else if (first >= 0xE0 && first <= 0xEF) {
        length = 3;
    } else if (first >= 0xF0 && first <= 0xF4) {
        length = 4;
    }

    if (length == 0 || length > size) {
        return 0;
    }

    for (size_t i = 1; i < length; i++) {
        if ((text[i] & 0xC0) != 0x80) {
            return 0;
        }
    }

    bool isTooLong = (first == 0xE0 && text[1] < 0xA0) || (first == 0xF0 && text[1] < 0x90);
    bool isTooLarge = (first == 0xED && text[1] > 0x9F) || (first == 0xF4 && text[1] > 0x8F);

    return isTooLong || isTooLarge ? 0 : length;
}

const char* findTextProblem(const char* text, size_t size) {
    size_t length = 0;

    for (size_t i = 0; i < size; i += length) {
        length = getCharacterLength((const unsigned char*)text + i, size - i);

        if (length == 0) {
            return "is not valid UTF-8";
        }

        if (text[i] == '\0' || strncmp(text + i, "\\u0000", 6) == 0) {
            return "contains a NUL character";
        }

        if (text[i] == '\\' && (text[i + 1] == '\\' || text[i + 1] == '"')) {
            length = 2;
        }
    }

    return NULL;
}

cJSON* parseText(const char* text) {
    pthread_mutex_lock(&parserLock);
    cJSON* root = cJSON_ParseWithOpts(text, NULL, true);
    pthread_mutex_unlock(&parserLock);

    return root;
}

/**
 * Compare two texts for qsort.
 * @param a The address of the first text.
 * @param b The address of the second text.
 * @return A negative number, 0 or a positive number, as strcmp.
 */
static int compareTexts(const void* a, const void* b) { return strcmp(*(const char* const*)a, *(const char* const*)b); }

/**
 * List a text of each child of an object, sorted: equal ones are then neighbours, which avoids comparing each with all.
 * @param parent The object.
 * @param key The key of the text in each child, or NULL for the own key of the child.
 * @param count Receives the number of texts.
 * @return The texts, to free, or NULL without memory.
 */
static const char** sortTexts(const cJSON* parent, const char* key, size_t* count) {
    const char** texts = (const char**)malloc(((size_t)cJSON_GetArraySize(parent) + 1) * sizeof(char*));
    *count = 0;

    for (const cJSON* item = parent->child; item != NULL && texts != NULL; item = item->next) {
        const char* text = key != NULL ? cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, key)) : item->string;

        if (text != NULL) {
            texts[*count] = text;
            (*count)++;
        }
    }

    if (texts != NULL) {
        qsort(texts, *count, sizeof(char*), compareTexts);
    }

    return texts;
}

/**
 * Find a key that appears twice in one object, without looking inside its values.
 * @param object The object.
 * @param key Receives the key, unchanged when there is none.
 * @return Whether there was enough memory.
 */
static bool findRepeatedKeyIn(const cJSON* object, const char** key) {
    size_t count = 0;
    const char** keys = sortTexts(object, NULL, &count);

    for (size_t i = 1; i < count && keys != NULL; i++) {
        if (strcmp(keys[i - 1], keys[i]) == 0) {
            *key = keys[i];
        }
    }

    free(keys);

    return keys != NULL;
}

/**
 * Add the arrays and the objects directly inside another one to a list.
 * @param parent The array or the object.
 * @param containers The list, completed.
 * @return Whether there was enough memory.
 */
static bool addContainers(const cJSON* parent, List* containers) {
    for (cJSON* item = parent->child; item != NULL; item = item->next) {
        if ((cJSON_IsObject(item) || cJSON_IsArray(item)) && !addToList(containers, item)) {
            return false;
        }
    }

    return true;
}

bool findRepeatedKey(const cJSON* root, const char** key) {
    List* containers = createList(NO_TYPE);
    bool isDone = containers != NULL && addToList(containers, (void*)root);
    *key = NULL;

    for (const NodeList* node = isDone ? containers->m_head : NULL; node != NULL && isDone && *key == NULL; node = node->m_next) {
        const cJSON* container = (const cJSON*)node->m_data;
        isDone = (!cJSON_IsObject(container) || findRepeatedKeyIn(container, key)) && addContainers(container, containers);
    }

    freeList(&containers);

    return isDone;
}

bool findSharedName(const cJSON* states, const cJSON* transitions, const char** name) {
    size_t actionCount = 0;
    size_t evaluationCount = 0;
    const char** actions = sortTexts(states, "action", &actionCount);
    const char** evaluations = sortTexts(transitions, "evaluation", &evaluationCount);
    bool isDone = actions != NULL && evaluations != NULL;
    *name = NULL;

    for (size_t i = 0, j = 0; isDone && i < actionCount && j < evaluationCount && *name == NULL;) {
        int order = strcmp(actions[i], evaluations[j]);

        if (order == 0) {
            *name = actions[i];
        } else if (order < 0) {
            i++;
        } else {
            j++;
        }
    }

    free(actions);
    free(evaluations);

    return isDone;
}

bool isFunctionName(const char* name) {
    size_t length = strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");

    return length > 0 && name[length] == '\0' && !(name[0] >= '0' && name[0] <= '9');
}
