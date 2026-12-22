/*
 * File: support.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#include "support/support.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char logText[1024];
static char path[1024];

void clearLog(void) { logText[0] = '\0'; }

void addToLog(const char* word) {
    size_t length = strlen(logText);

    snprintf(logText + length, sizeof(logText) - length, "%s%s", length > 0 ? " " : "", word);
}

const char* getLog(void) { return logText; }

State* addState(StateMachine* sm, int id, int parentId, bool isEncapsulating, void (*action)(void)) {
    State* state = csCreateState(id);

    if (state == NULL || csAddState(sm, state) != CS_ERR_OK) {
        abort();
    }

    csSetStParent(state, parentId);
    csSetStEncapsulatedModule(state, isEncapsulating);
    csSetStAction(state, action);

    return state;
}

Transition* addTransition(StateMachine* sm, int id, int idIn, int idOut, int (*evaluation)(void)) {
    Transition* transition = csCreateTransition(id);

    if (transition == NULL || csAddTransition(sm, transition) != CS_ERR_OK) {
        abort();
    }

    csSetTrInOutID(transition, idIn, idOut);
    csSetEvaluation(transition, evaluation);

    return transition;
}

const char* writeFile(const char* text) {
    snprintf(path, sizeof(path), "%s/machine_%ld.json", CS_TEST_OUTPUT_DIR, (long)getpid());
    FILE* file = fopen(path, "w");

    if (file == NULL || fputs(text, file) < 0 || fclose(file) != 0) {
        abort();
    }

    return path;
}
