/*
 * File: variable.c
 * Created Date: Wednesday, December 23rd 2026, 10:05:00 am
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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
static char* getStringLiteral(const char* text) {
    char* literal = copyText("\"", 1);

    for (; *text != '\0'; text++) {
        bool isPrintable = *text >= ' ' && *text <= '~';
        char* longer = !isPrintable ? formatText("%s\\%03o", literal, (unsigned)(unsigned char)*text) : formatText("%s%s%c", literal, strchr("\"\\?", *text) != NULL ? "\\" : "", *text);
        free(literal);
        literal = longer;
    }

    char* closed = formatText("%s\"", literal);
    free(literal);

    return closed;
}

/**
 * Write a number that is not whole with 15 digits, or 16 or 17 when it could not be read back to the same value.
 * @param number The number.
 * @return The number, to free.
 */
static char* getDoubleLiteral(double number) {
    char* literal = formatText("%.15g", number);

    for (int precision = 16; precision <= 17 && strtod(literal, NULL) != number; precision++) {
        free(literal);
        literal = formatText("%.*g", precision, number);
    }

    return literal;
}

/**
 * Check whether a number is whole. From 2 to the power 53, every double is.
 * @param number The number, finite.
 * @return Whether it is.
 */
static bool isWhole(double number) {
    const double limit = 9007199254740992.0;

    return number >= limit || number <= -limit || (double)(long long)number == number;
}

const char* describeVariable(const cJSON* variable, bool isCpp, VariableCode* code) {
    if (cJSON_IsBool(variable)) {
        VariableCode isTrue = {"bool", formatText("%s", cJSON_IsTrue(variable) ? "true" : "false"), isCpp ? NULL : "stdbool.h"};
        *code = isTrue;
        return NULL;
    }

    if (cJSON_IsString(variable)) {
        VariableCode text = {isCpp ? "std::string" : "const char*", getStringLiteral(variable->valuestring), isCpp ? "string" : NULL};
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
        VariableCode whole = {"int", formatText("%d", (int)number), NULL};
        *code = whole;
        return NULL;
    }

    if (isWhole(number)) {
        return "its value is a whole number too large for an int";
    }

    VariableCode real = {"double", getDoubleLiteral(number), NULL};
    *code = real;

    return NULL;
}
