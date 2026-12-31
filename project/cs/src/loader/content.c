/*
 * File: content.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#include "container/generic_list.h"

/* Held while cJSON reads a text. */
static pthread_mutex_t parser_lock = PTHREAD_MUTEX_INITIALIZER;

bool cs_content_read(FILE* file, char** text, size_t* size) {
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

size_t cs_content_get_character_length(const char* characters, size_t size) {
    const unsigned char* text = (const unsigned char*)characters;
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

    bool is_too_long = (first == 0xE0 && text[1] < 0xA0) || (first == 0xF0 && text[1] < 0x90);
    bool is_too_large = (first == 0xED && text[1] > 0x9F) || (first == 0xF4 && text[1] > 0x8F);

    return is_too_long || is_too_large ? 0 : length;
}

/**
 * Find bytes that are not UTF-8, or a NUL character.
 * @param text The text.
 * @param size The size of the text.
 * @param index Receives the place of what is returned.
 * @return What is wrong, or NULL.
 */
static const char* find_encoding_problem(const char* text, size_t size, size_t* index) {
    size_t length = 0;

    for (*index = 0; *index < size; *index += length) {
        length = cs_content_get_character_length(text + *index, size - *index);

        if (length == 0) {
            return "bytes that are not UTF-8";
        }

        if (text[*index] == '\0') {
            return "a NUL character";
        }
    }

    return NULL;
}

/**
 * Check whether a character is a digit, whatever the language of the program.
 * @param character The character.
 * @return Whether it is one.
 */
static bool is_digit(char character) { return character >= '0' && character <= '9'; }

/**
 * Read the four hexadecimal digits of an escaped character.
 * @param digits The digits, inside a text that ends with a NUL character.
 * @return The value, or -1 when they are not four digits.
 */
static int read_hexadecimal(const char* digits) {
    const char* const all = "0123456789abcdef0123456789ABCDEF";
    int value = 0;

    for (int i = 0; i < 4; i++) {
        const char* found = digits[i] != '\0' ? strchr(all, digits[i]) : NULL;

        if (found == NULL) {
            return -1;
        }

        value = value * 16 + (int)((found - all) % 16);
    }

    return value;
}

/**
 * Pass over an escaped character of a string.
 * @param cursor The place of the backslash, moved after the character. It is not moved when there is a problem.
 * @return What is wrong, or NULL.
 */
static const char* skip_escape(const char** cursor) {
    const char* text = *cursor;

    if (text[1] != '\0' && strchr("\"\\/bfnrt", text[1]) != NULL) {
        *cursor += 2;
        return NULL;
    }

    if (text[1] != 'u') {
        return "a backslash that escapes nothing of JSON";
    }

    int value = read_hexadecimal(text + 2);
    bool is_first_half = value >= 0xD800 && value <= 0xDBFF;
    int second = is_first_half && text[6] == '\\' && text[7] == 'u' ? read_hexadecimal(text + 8) : -1;

    if (value < 0) {
        return "\\u without four hexadecimal digits";
    }

    if (value == 0) {
        return "a NUL character";
    }

    if (value >= 0xD800 && value <= 0xDFFF && (second < 0xDC00 || second > 0xDFFF)) {
        return "half of a surrogate pair";
    }

    *cursor += is_first_half ? 12 : 6;

    return NULL;
}

/**
 * Pass over a string.
 * @param cursor The place of its first quote, moved after the last one, or to the problem.
 * @return What is wrong, or NULL.
 */
static const char* skip_string(const char** cursor) {
    const char* problem = NULL;
    (*cursor)++;

    while (**cursor != '"' && problem == NULL) {
        if (**cursor == '\0') {
            return "a text without its last quote";
        }

        if ((unsigned char)**cursor < 0x20) {
            return "a control character inside a text, which must be escaped";
        }

        if (**cursor == '\\') {
            problem = skip_escape(cursor);
        } else {
            (*cursor)++;
        }
    }

    *cursor += problem == NULL;

    return problem;
}

/**
 * Pass over digits.
 * @param cursor The place of the first one, moved after the last one.
 * @return Whether there was one.
 */
static bool skip_digits(const char** cursor) {
    const char* start = *cursor;

    while (is_digit(**cursor)) {
        (*cursor)++;
    }

    return *cursor != start;
}

/**
 * Pass over a number.
 * @param cursor The place of its first character, moved after the last one. It is not moved when there is a problem.
 * @return What is wrong, or NULL.
 */
static const char* skip_number(const char** cursor) {
    const char* end = *cursor + (**cursor == '-');
    const char* start = end;

    if (*end == '+') {
        return "a number that starts with +";
    }

    if (strncmp(end, "NaN", 3) == 0 || strncmp(end, "Infinity", 8) == 0) {
        return "NaN or Infinity, which are not numbers of JSON";
    }

    if (!skip_digits(&end)) {
        return *end == '.' ? "a number without a digit before its point" : "- without a number";
    }

    if (*start == '0' && end > start + 1) {
        return "a number that starts with a useless 0";
    }

    if (*end == '.') {
        end++;

        if (!skip_digits(&end)) {
            return "a number without a digit after its point";
        }
    }

    if (*end == 'e' || *end == 'E') {
        end++;
        end += *end == '+' || *end == '-';

        if (!skip_digits(&end)) {
            return "a number without a digit after its e";
        }
    }

    *cursor = end;

    return NULL;
}

/**
 * Pass over a value that contains no other: a string, a number, true, false or null.
 * @param cursor The place of its first character, moved after the last one, or to the problem.
 * @return What is wrong, or NULL.
 */
static const char* skip_simple_value(const char** cursor) {
    const char* const words[] = {"true", "false", "null"};

    if (**cursor == '"') {
        return skip_string(cursor);
    }

    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (strncmp(*cursor, words[i], strlen(words[i])) == 0) {
            *cursor += strlen(words[i]);
            return NULL;
        }
    }

    if (is_digit(**cursor) || (**cursor != '\0' && strchr("+-.NI", **cursor) != NULL)) {
        return skip_number(cursor);
    }

    return "a value is expected";
}

/**
 * Pass over the key of an object, and the colon that follows it.
 * @param cursor The place of the key, moved after the colon, or to the problem.
 * @return What is wrong, or NULL.
 */
static const char* skip_key(const char** cursor) {
    if (**cursor != '"') {
        return "a key between quotes is expected";
    }

    const char* problem = skip_string(cursor);

    if (problem == NULL) {
        *cursor += strspn(*cursor, " \t\r\n");
        problem = **cursor == ':' ? NULL : "a colon is expected after a key";
    }

    *cursor += problem == NULL;

    return problem;
}

/**
 * Pass over a comma and what closes objects and lists, after a value.
 * @param cursor The place after the value, moved to the next value or key, to the end of the text, or to the problem.
 * @param closings What closes each object and list still open, outermost first.
 * @param depth The number of them, reduced.
 * @return What is wrong, or NULL.
 */
static const char* skip_after_value(const char** cursor, const char* closings, size_t* depth) {
    *cursor += strspn(*cursor, " \t\r\n");

    while (*depth > 0 && **cursor == closings[*depth - 1]) {
        (*depth)--;
        (*cursor)++;
        *cursor += strspn(*cursor, " \t\r\n");
    }

    if (*depth == 0) {
        return **cursor == '\0' ? NULL : "something after the end of the machine";
    }

    if (**cursor != ',') {
        return closings[*depth - 1] == '}' ? "a comma or } is expected" : "a comma or ] is expected";
    }

    const char* next = *cursor + 1 + strspn(*cursor + 1, " \t\r\n");

    if (*next == '}' || *next == ']') {
        return "a comma before a closing bracket";
    }

    *cursor = next;

    return NULL;
}

/**
 * Find what is not JSON in a text in UTF-8 without NUL characters. What is still open is kept in an array, not in calls inside
 * each other, so a file cannot fill the stack.
 * @param cursor The start of the text, moved to the problem.
 * @return What is wrong, or NULL.
 */
static const char* find_syntax_problem(const char** cursor) {
    char closings[CS_CONTENT_MAX_NESTING];
    size_t depth = 0;
    const char* problem = strncmp(*cursor, "\xEF\xBB\xBF", 3) == 0 ? "a byte order mark" : NULL;
    bool is_done = false;
    *cursor += problem == NULL ? strspn(*cursor, " \t\r\n") : 0;

    while (problem == NULL && !is_done) {
        bool is_container = false;

        if (depth > 0 && closings[depth - 1] == '}') {
            problem = skip_key(cursor);
            *cursor += problem == NULL ? strspn(*cursor, " \t\r\n") : 0;
        }

        if (problem == NULL && (**cursor == '{' || **cursor == '[')) {
            if (depth == CS_CONTENT_MAX_NESTING) {
                return "more than 64 levels of objects and lists";
            }

            closings[depth] = **cursor == '{' ? '}' : ']';
            depth++;
            (*cursor)++;
            *cursor += strspn(*cursor, " \t\r\n");
            is_container = **cursor != closings[depth - 1];
        } else if (problem == NULL) {
            problem = skip_simple_value(cursor);
        }

        if (problem == NULL && !is_container) {
            problem = skip_after_value(cursor, closings, &depth);
            is_done = depth == 0;
        }
    }

    return problem;
}

cs_text_problem_t cs_content_find_text_problem(const char* text, size_t size) {
    cs_text_problem_t problem = {NULL, 1, 1};
    size_t index = 0;
    problem.text = find_encoding_problem(text, size, &index);

    if (problem.text == NULL) {
        const char* cursor = text;
        problem.text = find_syntax_problem(&cursor);
        index = (size_t)(cursor - text);
    }

    for (size_t i = 0; i < index && problem.text != NULL; i++) {
        bool is_first_byte = ((unsigned char)text[i] & 0xC0) != 0x80;
        problem.column = text[i] == '\n' ? 1 : problem.column + is_first_byte;
        problem.line += text[i] == '\n';
    }

    return problem;
}

cJSON* cs_content_parse_text(const char* text) {
    pthread_mutex_lock(&parser_lock);
    cJSON* root = cJSON_ParseWithOpts(text, NULL, true);
    pthread_mutex_unlock(&parser_lock);

    return root;
}

/**
 * Compare two texts for qsort.
 * @param a The address of the first text.
 * @param b The address of the second text.
 * @return A negative number, 0 or a positive number, as strcmp.
 */
static int compare_texts(const void* a, const void* b) { return strcmp(*(const char* const*)a, *(const char* const*)b); }

/**
 * List a text of each child of an object, sorted: equal ones are then neighbours, which avoids comparing each with all.
 * @param parent The object.
 * @param key The key of the text in each child, or NULL for the own key of the child.
 * @param count Receives the number of texts.
 * @return The texts, to free, or NULL without memory.
 */
static const char** sort_texts(const cJSON* parent, const char* key, size_t* count) {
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
        qsort(texts, *count, sizeof(char*), compare_texts);
    }

    return texts;
}

/**
 * Find a key that appears twice in one object, without looking inside its values.
 * @param object The object.
 * @param key Receives the key, unchanged when there is none.
 * @return Whether there was enough memory.
 */
static bool find_repeated_key_in(const cJSON* object, const char** key) {
    size_t count = 0;
    const char** keys = sort_texts(object, NULL, &count);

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
static bool add_containers(const cJSON* parent, cs_list_t* containers) {
    for (cJSON* item = parent->child; item != NULL; item = item->next) {
        if ((cJSON_IsObject(item) || cJSON_IsArray(item)) && !cs_generic_list_add(containers, item)) {
            return false;
        }
    }

    return true;
}

bool cs_content_find_repeated_key(const cJSON* root, const char** key) {
    cs_list_t* containers = cs_generic_list_create(CS_DATA_TYPE_NO_TYPE);
    bool is_done = containers != NULL && cs_generic_list_add(containers, (void*)root);
    *key = NULL;

    for (const cs_node_list_t* node = is_done ? containers->head : NULL; node != NULL && is_done && *key == NULL; node = node->next) {
        const cJSON* container = (const cJSON*)node->data;
        is_done = (!cJSON_IsObject(container) || find_repeated_key_in(container, key)) && add_containers(container, containers);
    }

    cs_generic_list_free(&containers);

    return is_done;
}

bool cs_content_find_shared_name(const cJSON* states, const cJSON* transitions, const char** name) {
    size_t action_count = 0;
    size_t evaluation_count = 0;
    const char** actions = sort_texts(states, "action", &action_count);
    const char** evaluations = sort_texts(transitions, "evaluation", &evaluation_count);
    bool is_done = actions != NULL && evaluations != NULL;
    *name = NULL;

    for (size_t i = 0, j = 0; is_done && i < action_count && j < evaluation_count && *name == NULL;) {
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

    return is_done;
}

bool cs_content_is_function_name(const char* name) {
    size_t length = strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");

    return length > 0 && name[length] == '\0' && !(name[0] >= '0' && name[0] <= '9');
}
