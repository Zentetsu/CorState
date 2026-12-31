/*
 * File: tokenizer.h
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

#ifndef CS_TOKENIZER_H
#define CS_TOKENIZER_H

#include <stdbool.h>
#include <stddef.h>

typedef enum { TOKEN_END, TOKEN_NEWLINE, TOKEN_COMMENT, TOKEN_WORD, TOKEN_NUMBER, TOKEN_STRING, TOKEN_CHARACTER, TOKEN_SIGN } cs_token_type_t;

/* A piece of C or C++. Comments and newlines are tokens too, because they tell where a line can be added. */
typedef struct {
    cs_token_type_t type;
    const char* start;
    size_t length;
    const char* problem; /* what is wrong, or NULL */
} cs_token_t;

/**
 * Read the next token of a text, whatever the length of its lines.
 * @param text The text, which ends with a NUL character.
 * @param position The position in the text, moved after the token.
 * @return The token; TOKEN_END at the end of the text.
 */
cs_token_t csg_tokenizer_read_token(const char* text, size_t* position);

/**
 * Compare a token to a word or a sign.
 * @param token The token.
 * @param word The word.
 * @return Whether they are the same.
 */
bool csg_tokenizer_is_token(const cs_token_t* token, const char* word);

/**
 * Check whether a token is one of several words.
 * @param token The token.
 * @param list The words, each between two spaces.
 * @return Whether it is one of them.
 */
bool csg_tokenizer_is_token_in(const cs_token_t* token, const char* list);

#endif /* CS_TOKENIZER_H */
