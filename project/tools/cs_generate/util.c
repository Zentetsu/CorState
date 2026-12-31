/*
 * File: util.c
 * Created Date: Tuesday, December 22nd 2026, 4:40:36 pm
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

#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * Stop the program when there is no memory. No file is being written at that time.
 * @param memory The memory received.
 * @return The same memory, never NULL.
 */
static void* needMemory(void* memory) {
    if (memory == NULL) {
        printMessage("no memory");
        exit(EXIT_BAD_SOURCE);
    }

    return memory;
}

void printMessage(const char* format, ...) {
    va_list args;

    fputs("generateStateMachine: ", stderr);
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}

void* growArray(void* array, size_t count, size_t size) {
    if (count > 0 && (count & (count - 1)) != 0) {
        return array;
    }

    return needMemory(realloc(array, (count > 0 ? 2 * count : 1) * size));
}

char* copyText(const char* text, size_t length) {
    char* copy = (char*)needMemory(malloc(length + 1));

    memcpy(copy, text, length);
    copy[length] = '\0';

    return copy;
}

char* formatText(const char* format, ...) {
    va_list args;

    va_start(args, format);
    int length = vsnprintf(NULL, 0, format, args);
    va_end(args);

    char* text = (char*)needMemory(length >= 0 ? malloc((size_t)length + 1) : NULL);

    va_start(args, format);
    vsnprintf(text, (size_t)length + 1, format, args);
    va_end(args);

    return text;
}

const char* getFileName(const char* path) {
    const char* slash = strrchr(path, '/');

    return slash != NULL ? slash + 1 : path;
}
