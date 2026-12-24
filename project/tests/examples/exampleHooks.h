/*
 * File: exampleHooks.h
 * Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Thu Dec 24 2026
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

#ifndef EXAMPLE_HOOKS_H
#define EXAMPLE_HOOKS_H

/* Included by the compiler before each source of an example (-include), so that a test waits less, and sees each file that the example
 * saves. The example itself does not know it. */

#include <corstate/corstate.h>
#include <stdio.h>
#include <time.h>

/**
 * Take the place of nanosleep, ten times shorter.
 * @param duration The time asked for, less than a second.
 * @param left Receives the time left when a signal arrives, or NULL.
 * @return The result of nanosleep.
 */
static inline int pauseLess(const struct timespec* duration, struct timespec* left) {
    struct timespec shorter = {0, duration->tv_nsec / 10};

    return nanosleep(&shorter, left);
}

/**
 * Take the place of csSaveTrace, and keep a copy of each file saved: saved.0.jsonl, saved.1.jsonl... Two calls are never made at the same
 * time in an example.
 * @param sm The state machine.
 * @param path The path of the file.
 * @return The error code of csSaveTrace.
 */
static inline CsError saveAndKeep(const StateMachine* sm, const char* path) {
    static int savedCount = 0;
    char copyPath[32];
    CsError error = csSaveTrace(sm, path);
    FILE* file = error == CS_ERR_OK ? fopen(path, "rb") : NULL;
    snprintf(copyPath, sizeof(copyPath), "saved.%d.jsonl", savedCount);
    FILE* copy = file != NULL ? fopen(copyPath, "wb") : NULL;

    for (int character = copy != NULL ? fgetc(file) : EOF; character != EOF; character = fgetc(file)) {
        fputc(character, copy);
    }

    if (file != NULL) {
        fclose(file);
    }

    if (copy != NULL) {
        fclose(copy);
        savedCount++;
    }

    return error;
}

#define nanosleep pauseLess
#define csSaveTrace saveAndKeep

#endif /* EXAMPLE_HOOKS_H */
