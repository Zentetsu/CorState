/*
 * File: tokenizer.h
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

#ifndef TOKENIZER_H
#define TOKENIZER_H

#include <stdbool.h>
#include <stddef.h>

typedef enum TokenType { TOKEN_END, TOKEN_NEWLINE, TOKEN_COMMENT, TOKEN_WORD, TOKEN_NUMBER, TOKEN_STRING, TOKEN_CHARACTER, TOKEN_SIGN } TokenType;

/* A piece of C or C++. Comments and newlines are tokens too, because they tell where a line can be added. */
typedef struct Token {
    TokenType m_type;
    const char* m_start;
    size_t m_length;
    const char* m_problem; /* what is wrong, or NULL */
} Token;

/**
 * Read the next token of a text, whatever the length of its lines.
 * @param text The text, which ends with a NUL character.
 * @param position The position in the text, moved after the token.
 * @return The token; TOKEN_END at the end of the text.
 */
Token readToken(const char* text, size_t* position);

/**
 * Compare a token to a word or a sign.
 * @param token The token.
 * @param word The word.
 * @return Whether they are the same.
 */
bool isToken(const Token* token, const char* word);

/**
 * Check whether a token is one of several words.
 * @param token The token.
 * @param list The words, each between two spaces.
 * @return Whether it is one of them.
 */
bool isTokenIn(const Token* token, const char* list);

#endif /* TOKENIZER_H */
