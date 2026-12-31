/*
 * File: variable.c
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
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

#include "variable.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

/**
 * Write a string of C or C++ that gives the same bytes with any compiler. Those that are not printable ASCII are written in octal,
 * always with three digits, so that a digit can follow. A ? is escaped, or it could start a trigraph.
 * @param text The content of the string.
 * @return The string with its quotes, to free.
 */
static char* get_string_literal(const char* text) {
    char* literal = csg_util_copy_text("\"", 1);

    for (; *text != '\0'; text++) {
        bool is_printable = *text >= ' ' && *text <= '~';
        char* longer =
            !is_printable ? csg_util_format_text("%s\\%03o", literal, (unsigned)(unsigned char)*text) : csg_util_format_text("%s%s%c", literal, strchr("\"\\?", *text) != NULL ? "\\" : "", *text);
        free(literal);
        literal = longer;
    }

    char* closed = csg_util_format_text("%s\"", literal);
    free(literal);

    return closed;
}

/**
 * Write a number that is not whole with 15 digits, or 16 or 17 when it could not be read back to the same value.
 * @param number The number.
 * @return The number, to free.
 */
static char* get_double_literal(double number) {
    char* literal = csg_util_format_text("%.15g", number);

    for (int precision = 16; precision <= 17 && strtod(literal, NULL) != number; precision++) {
        free(literal);
        literal = csg_util_format_text("%.*g", precision, number);
    }

    return literal;
}

/**
 * Check whether a number is whole. From 2 to the power 53, every double is.
 * @param number The number, finite.
 * @return Whether it is.
 */
static bool is_whole(double number) {
    const double limit = 9007199254740992.0;

    return number >= limit || number <= -limit || (double)(long long)number == number;
}

const char* csg_variable_describe(const cJSON* variable, bool is_cpp, cs_variable_code_t* code) {
    if (cJSON_IsBool(variable)) {
        cs_variable_code_t is_true = {"bool", csg_util_format_text("%s", cJSON_IsTrue(variable) ? "true" : "false"), is_cpp ? NULL : "stdbool.h"};
        *code = is_true;
        return NULL;
    }

    if (cJSON_IsString(variable)) {
        cs_variable_code_t text = {is_cpp ? "std::string" : "const char*", get_string_literal(variable->valuestring), is_cpp ? "string" : NULL};
        *code = text;
        return NULL;
    }

    if (!cJSON_IsNumber(variable)) {
        return "its value does not tell its type";
    }

    double number = variable->valuedouble;

    if (!isfinite(number)) {
        return "its value is too large for a double";
    }

    if (number >= -2147483648.0 && number <= 2147483647.0 && (double)(int)number == number) {
        cs_variable_code_t whole = {"int", csg_util_format_text("%d", (int)number), NULL};
        *code = whole;
        return NULL;
    }

    if (is_whole(number)) {
        return "its value is a whole number too large for an int";
    }

    cs_variable_code_t real = {"double", get_double_literal(number), NULL};
    *code = real;

    return NULL;
}
