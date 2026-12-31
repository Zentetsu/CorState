/*
 * File: example_hooks.h
 * Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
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

#ifndef CS_EXAMPLE_HOOKS_H
#define CS_EXAMPLE_HOOKS_H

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
static inline int pause_less(const struct timespec* duration, struct timespec* left) {
    struct timespec shorter = {0, duration->tv_nsec / 10};

    return nanosleep(&shorter, left);
}

/**
 * Take the place of cs_save_trace, and keep a copy of each file saved: saved.0.jsonl, saved.1.jsonl... Two calls are never made at the same
 * time in an example.
 * @param sm The state machine.
 * @param path The path of the file.
 * @return The error code of cs_save_trace.
 */
static inline cs_err_t save_and_keep(const cs_state_machine_t* sm, const char* path) {
    static int saved_count = 0;
    char copy_path[32];
    cs_err_t error = cs_save_trace(sm, path);
    FILE* file = error == CS_ERR_OK ? fopen(path, "rb") : NULL;
    snprintf(copy_path, sizeof(copy_path), "saved.%d.jsonl", saved_count);
    FILE* copy = file != NULL ? fopen(copy_path, "wb") : NULL;

    for (int character = copy != NULL ? fgetc(file) : EOF; character != EOF; character = fgetc(file)) {
        fputc(character, copy);
    }

    if (file != NULL) {
        fclose(file);
    }

    if (copy != NULL) {
        fclose(copy);
        saved_count++;
    }

    return error;
}

#define nanosleep pause_less
#define cs_save_trace save_and_keep

#endif /* CS_EXAMPLE_HOOKS_H */
