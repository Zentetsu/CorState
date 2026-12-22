/*
 * File: tokenizer.c
 * Created Date: Tuesday, December 22nd 2026, 4:42:40 pm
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

#include "tokenizer.h"

#include <ctype.h>
#include <string.h>

/**
 * Get the length of a backslash followed by a newline, which joins two lines.
 * @param text The position in the text.
 * @return The length, or 0 when there is none.
 */
static size_t getSpliceLength(const char* text) {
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
static bool isWordCharacter(char character) { return isalnum((unsigned char)character) || character == '_' || character == '$' || (unsigned char)character >= 128; }

/**
 * Find the end of a comment that ends with its line.
 * @param text The start of the comment.
 * @return Its length.
 */
static size_t getLineCommentLength(const char* text) {
    size_t length = 0;

    while (text[length] != '\0' && text[length] != '\n') {
        size_t splice = getSpliceLength(text + length);
        length += splice > 0 ? splice : 1;
    }

    return length;
}

/**
 * Find the end of a string or of a character. It cannot go past the end of its line.
 * @param text The opening quote.
 * @param isClosed Receives whether the closing quote was found.
 * @return The length, with the quotes.
 */
static size_t getQuotedLength(const char* text, bool* isClosed) {
    size_t length = 1;

    while (text[length] != '\0' && text[length] != '\n' && text[length] != text[0]) {
        size_t splice = getSpliceLength(text + length);
        length += splice > 0 ? splice : (text[length] == '\\' && text[length + 1] != '\0' && text[length + 1] != '\n' ? 2 : 1);
    }

    *isClosed = text[length] == text[0];

    return length + (*isClosed ? 1 : 0);
}

/**
 * Find the end of a C++ raw string, R"x(...)x".
 * @param text The opening quote.
 * @param isClosed Receives whether the end was found.
 * @return The length, with the quotes.
 */
static size_t getRawStringLength(const char* text, bool* isClosed) {
    size_t delimiter = strcspn(text + 1, "( )\\\n");
    const char* end = text[1 + delimiter] == '(' ? strchr(text + 2 + delimiter, ')') : NULL;

    while (end != NULL && (strncmp(end + 1, text + 1, delimiter) != 0 || end[1 + delimiter] != '"')) {
        end = strchr(end + 1, ')');
    }

    *isClosed = end != NULL;

    return end != NULL ? (size_t)(end - text) + delimiter + 2 : strlen(text);
}

/**
 * Find the end of a number, with its exponent, its suffix and the quotes between its digits.
 * @param text The start of the number.
 * @return Its length.
 */
static size_t getNumberLength(const char* text) {
    size_t length = 1;

    while (isWordCharacter(text[length]) || text[length] == '.' || (text[length] == '\'' && isalnum((unsigned char)text[length + 1])) ||
           ((text[length] == '+' || text[length] == '-') && strchr("eEpP", text[length - 1]) != NULL)) {
        length++;
    }

    return length;
}

/**
 * Read a token that starts with a quote.
 * @param token The token, which starts at the quote.
 * @param isRaw Whether it is a C++ raw string.
 */
static void readQuoted(Token* token, bool isRaw) {
    bool isClosed = false;

    token->m_type = *token->m_start == '"' ? TOKEN_STRING : TOKEN_CHARACTER;
    token->m_length = isRaw ? getRawStringLength(token->m_start, &isClosed) : getQuotedLength(token->m_start, &isClosed);
    token->m_problem = isClosed ? NULL : "a string or a character is not closed";
}

/**
 * Read a comment.
 * @param token The token, which starts at the comment.
 */
static void readComment(Token* token) {
    token->m_type = TOKEN_COMMENT;

    if (token->m_start[1] == '/') {
        token->m_length = getLineCommentLength(token->m_start);
        return;
    }

    const char* end = strstr(token->m_start + 2, "*/");
    token->m_length = end != NULL ? (size_t)(end - token->m_start) + 2 : strlen(token->m_start);
    token->m_problem = end != NULL ? NULL : "a comment is not closed";
}

/**
 * Check whether the word before a quote announces a raw string.
 * @param text The text.
 * @param quote The position of the quote.
 * @return Whether the word is R, LR, uR, UR or u8R.
 */
static bool isRawPrefix(const char* text, size_t quote) {
    size_t start = quote;

    while (start > 0 && isWordCharacter(text[start - 1])) {
        start--;
    }

    Token prefix = {TOKEN_WORD, text + start, quote - start, NULL};

    return text[quote] == '"' && isTokenIn(&prefix, " R LR uR UR u8R ");
}

Token readToken(const char* text, size_t* position) {
    size_t start = *position;

    while (text[start] == ' ' || text[start] == '\t' || text[start] == '\r' || text[start] == '\f' || text[start] == '\v' || getSpliceLength(text + start) > 0) {
        size_t splice = getSpliceLength(text + start);
        start += splice > 0 ? splice : 1;
    }

    Token token = {TOKEN_SIGN, text + start, 1, NULL};
    char first = text[start];
    char second = first != '\0' ? text[start + 1] : '\0';

    if (first == '\0') {
        token.m_type = TOKEN_END;
        token.m_length = 0;
    } else if (first == '\n') {
        token.m_type = TOKEN_NEWLINE;
    } else if (first == '/' && (second == '/' || second == '*')) {
        readComment(&token);
    } else if (first == '"' || first == '\'') {
        readQuoted(&token, isRawPrefix(text, start));
    } else if (isdigit((unsigned char)first) || (first == '.' && isdigit((unsigned char)second))) {
        token.m_type = TOKEN_NUMBER;
        token.m_length = getNumberLength(token.m_start);
    } else if (isWordCharacter(first)) {
        token.m_type = TOKEN_WORD;
        while (isWordCharacter(token.m_start[token.m_length])) {
            token.m_length++;
        }
    }

    *position = start + token.m_length;

    return token;
}

bool isToken(const Token* token, const char* word) { return strlen(word) == token->m_length && strncmp(token->m_start, word, token->m_length) == 0; }

bool isTokenIn(const Token* token, const char* list) {
    for (const char* word = list + 1; *word != '\0'; word += strcspn(word, " ") + 1) {
        if (strcspn(word, " ") == token->m_length && strncmp(word, token->m_start, token->m_length) == 0) {
            return true;
        }
    }

    return false;
}
