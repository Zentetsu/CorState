/*
 * File: mainLive.c
 * Created Date: Thursday, December 24th 2026, 10:10:00 am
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

/* The machine of main.c, for a longer time, and its trace saved again and again while it runs. */

#include <pthread.h>
#include <stdio.h>
#include <time.h>

#include "blink.h"

static pthread_mutex_t running = PTHREAD_MUTEX_INITIALIZER; /* held by main while the machine runs */
static int saveCount = 0;                                   /* for the saving thread only, until it ends */

/**
 * Save the trace every tenth of a second, until the run is over. The machine never waits for it. A save that fails is told once, and
 * the next ones are still tried.
 * @param argument The machine.
 * @return NULL.
 */
static void* saveAgain(void* argument) {
    const StateMachine* sm = (const StateMachine*)argument;
    const struct timespec pause = {0, 100000000L};
    bool isFailureTold = false;

    while (pthread_mutex_trylock(&running) != 0) {
        if (csSaveTrace(sm, "blink.trace.jsonl") == CS_ERR_OK) {
            saveCount++;
        } else if (!isFailureTold) {
            fprintf(stderr, "blink.trace.jsonl was not saved\n");
            isFailureTold = true;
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
    StateMachine* sm = csCreateStateMachine("blink");
    pthread_t saver;

    if (csLoadJSONFile(sm, "blink.json", false) != CS_ERR_OK) {
        fprintf(stderr, "%s\n", csGetError(sm)->m_message);
        csFreeStateMachine(&sm);
        return 1;
    }

    blinkGoal = 500;
    pthread_mutex_lock(&running);

    if (csStartTrace(sm, 10000, true) != CS_ERR_OK || pthread_create(&saver, NULL, saveAgain, sm) != 0) {
        fprintf(stderr, "the trace cannot be saved during the run\n");
        csFreeStateMachine(&sm);
        return 1;
    }

    CsStatus status = csStart(sm);
    pthread_mutex_unlock(&running);
    pthread_join(saver, NULL);
    printf("saved %d times during the run\n", saveCount);

    if (status == CS_STATUS_ERROR) {
        fprintf(stderr, "%s\n", csGetError(sm)->m_message);
    }

    CsError error = csSaveTrace(sm, "blink.trace.jsonl");

    if (error != CS_ERR_OK) {
        fprintf(stderr, "blink.trace.jsonl was not saved\n");
    }

    csFreeStateMachine(&sm);

    return status == CS_STATUS_FINISHED && error == CS_ERR_OK ? 0 : 1;
}
