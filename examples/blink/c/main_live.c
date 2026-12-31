/*
 * File: main_live.c
 * Created Date: Thursday, December 24th 2026, 10:10:00 am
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

/* The machine of main.c, for a longer time, and its trace saved again and again while it runs. */

#include <pthread.h>
#include <stdio.h>
#include <time.h>

#include "blink.h"

static pthread_mutex_t running = PTHREAD_MUTEX_INITIALIZER; /* held by main while the machine runs */
static int save_count = 0;                                  /* for the saving thread only, until it ends */

/**
 * Save the trace every tenth of a second, until the run is over. The machine never waits for it. A save that fails is told once, and
 * the next ones are still tried.
 * @param argument The machine.
 * @return NULL.
 */
static void* save_again(void* argument) {
    const cs_state_machine_t* sm = (const cs_state_machine_t*)argument;
    const struct timespec pause = {0, 100000000L};
    bool is_failure_told = false;

    while (pthread_mutex_trylock(&running) != 0) {
        if (cs_save_trace(sm, "blink.trace.jsonl") == CS_ERR_OK) {
            save_count++;
        } else if (!is_failure_told) {
            fprintf(stderr, "blink.trace.jsonl was not saved\n");
            is_failure_told = true;
        }

        nanosleep(&pause, NULL);
    }

    pthread_mutex_unlock(&running);

    return NULL;
}

/**
 * Run the machine of blink.json, with a thread that saves its trace.
 * @return 0, or 1 when something went wrong.
 */
int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("blink");
    pthread_t saver;

    if (cs_load_json_file(sm, "blink.json", false) != CS_ERR_OK) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
        cs_free_state_machine(&sm);
        return 1;
    }

    blink_goal = 500;
    pthread_mutex_lock(&running);

    if (cs_start_trace(sm, 10000, true) != CS_ERR_OK || pthread_create(&saver, NULL, save_again, sm) != 0) {
        fprintf(stderr, "the trace cannot be saved during the run\n");
        cs_free_state_machine(&sm);
        return 1;
    }

    cs_status_t status = cs_start(sm);
    pthread_mutex_unlock(&running);
    pthread_join(saver, NULL);
    printf("saved %d times during the run\n", save_count);

    if (status == CS_STATUS_ERROR) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
    }

    cs_err_t error = cs_save_trace(sm, "blink.trace.jsonl");

    if (error != CS_ERR_OK) {
        fprintf(stderr, "blink.trace.jsonl was not saved\n");
    }

    cs_free_state_machine(&sm);

    return status == CS_STATUS_FINISHED && error == CS_ERR_OK ? 0 : 1;
}
