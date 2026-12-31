/*
 * File: tokenizer.c
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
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

#include "tokenizer.h"

#include <ctype.h>
#include <string.h>

/**
 * Get the length of a backslash followed by a newline, which joins two lines.
 * @param text The position in the text.
 * @return The length, or 0 when there is none.
 */
static size_t get_splice_length(const char* text) {
    if (text[0] != '\\') {
        return 0;
    }

    return text[1] == '\n' ? 2 : (text[1] == '\r' && text[2] == '\n' ? 3 : 0);
}

/**
 * Check whether a character can be in a word. Any byte of a UTF-8 character can.
 * @param character The character.
 * @return Whether it can.
 */
static bool is_word_character(char character) { return isalnum((unsigned char)character) || character == '_' || character == '$' || (unsigned char)character >= 128; }

/**
 * Find the end of a comment that ends with its line.
 * @param text The start of the comment.
 * @return Its length.
 */
static size_t get_line_comment_length(const char* text) {
    size_t length = 0;

    while (text[length] != '\0' && text[length] != '\n') {
        size_t splice = get_splice_length(text + length);
        length += splice > 0 ? splice : 1;
    }

    return length;
}

/**
 * Find the end of a string or of a character. It cannot go past the end of its line.
 * @param text The opening quote.
 * @param is_closed Receives whether the closing quote was found.
 * @return The length, with the quotes.
 */
static size_t get_quoted_length(const char* text, bool* is_closed) {
    size_t length = 1;

    while (text[length] != '\0' && text[length] != '\n' && text[length] != text[0]) {
        size_t splice = get_splice_length(text + length);
        length += splice > 0 ? splice : (text[length] == '\\' && text[length + 1] != '\0' && text[length + 1] != '\n' ? 2 : 1);
    }

    *is_closed = text[length] == text[0];

    return length + (*is_closed ? 1 : 0);
}

/**
 * Find the end of a C++ raw string, R"x(...)x".
 * @param text The opening quote.
 * @param is_closed Receives whether the end was found.
 * @return The length, with the quotes.
 */
static size_t get_raw_string_length(const char* text, bool* is_closed) {
    size_t delimiter = strcspn(text + 1, "( )\\\n");
    const char* end = text[1 + delimiter] == '(' ? strchr(text + 2 + delimiter, ')') : NULL;

    while (end != NULL && (strncmp(end + 1, text + 1, delimiter) != 0 || end[1 + delimiter] != '"')) {
        end = strchr(end + 1, ')');
    }

    *is_closed = end != NULL;

    return end != NULL ? (size_t)(end - text) + delimiter + 2 : strlen(text);
}

/**
 * Find the end of a number, with its exponent, its suffix and the quotes between its digits.
 * @param text The start of the number.
 * @return Its length.
 */
static size_t get_number_length(const char* text) {
    size_t length = 1;

    while (is_word_character(text[length]) || text[length] == '.' || (text[length] == '\'' && isalnum((unsigned char)text[length + 1])) ||
           ((text[length] == '+' || text[length] == '-') && strchr("eEpP", text[length - 1]) != NULL)) {
        length++;
    }

    return length;
}

/**
 * Read a token that starts with a quote.
 * @param token The token, which starts at the quote.
 * @param is_raw Whether it is a C++ raw string.
 */
static void read_quoted(cs_token_t* token, bool is_raw) {
    bool is_closed = false;

    token->type = *token->start == '"' ? TOKEN_STRING : TOKEN_CHARACTER;
    token->length = is_raw ? get_raw_string_length(token->start, &is_closed) : get_quoted_length(token->start, &is_closed);
    token->problem = is_closed ? NULL : "a string or a character is not closed";
}

/**
 * Read a comment.
 * @param token The token, which starts at the comment.
 */
static void read_comment(cs_token_t* token) {
    token->type = TOKEN_COMMENT;

    if (token->start[1] == '/') {
        token->length = get_line_comment_length(token->start);
        return;
    }

    const char* end = strstr(token->start + 2, "*/");
    token->length = end != NULL ? (size_t)(end - token->start) + 2 : strlen(token->start);
    token->problem = end != NULL ? NULL : "a comment is not closed";
}

/**
 * Check whether the word before a quote announces a raw string.
 * @param text The text.
 * @param quote The position of the quote.
 * @return Whether the word is R, LR, uR, UR or u8R.
 */
static bool is_raw_prefix(const char* text, size_t quote) {
    size_t start = quote;

    while (start > 0 && is_word_character(text[start - 1])) {
        start--;
    }

    cs_token_t prefix = {TOKEN_WORD, text + start, quote - start, NULL};

    return text[quote] == '"' && csg_tokenizer_is_token_in(&prefix, " R LR uR UR u8R ");
}

cs_token_t csg_tokenizer_read_token(const char* text, size_t* position) {
    size_t start = *position;

    while (text[start] == ' ' || text[start] == '\t' || text[start] == '\r' || text[start] == '\f' || text[start] == '\v' || get_splice_length(text + start) > 0) {
        size_t splice = get_splice_length(text + start);
        start += splice > 0 ? splice : 1;
    }

    cs_token_t token = {TOKEN_SIGN, text + start, 1, NULL};
    char first = text[start];
    char second = first != '\0' ? text[start + 1] : '\0';

    if (first == '\0') {
        token.type = TOKEN_END;
        token.length = 0;
    } else if (first == '\n') {
        token.type = TOKEN_NEWLINE;
    } else if (first == '/' && (second == '/' || second == '*')) {
        read_comment(&token);
    } else if (first == '"' || first == '\'') {
        read_quoted(&token, is_raw_prefix(text, start));
    } else if (isdigit((unsigned char)first) || (first == '.' && isdigit((unsigned char)second))) {
        token.type = TOKEN_NUMBER;
        token.length = get_number_length(token.start);
    } else if (is_word_character(first)) {
        token.type = TOKEN_WORD;
        while (is_word_character(token.start[token.length])) {
            token.length++;
        }
    }

    *position = start + token.length;

    return token;
}

bool csg_tokenizer_is_token(const cs_token_t* token, const char* word) { return strlen(word) == token->length && strncmp(token->start, word, token->length) == 0; }

bool csg_tokenizer_is_token_in(const cs_token_t* token, const char* list) {
    for (const char* word = list + 1; *word != '\0'; word += strcspn(word, " ") + 1) {
        if (strcspn(word, " ") == token->length && strncmp(word, token->start, token->length) == 0) {
            return true;
        }
    }

    return false;
}
