/*
 * File: trace.c
 * Created Date: Wednesday, December 23rd 2026, 2:40:00 pm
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

/* For realpath, which is not in C11. */
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "corstate/corstate.h"
#include "loader/content.h"
#include "machine/stateMachine.h"
#include "report/report.h"
#include "trace/recorder.h"

#define NAME_ATTEMPTS 1000 /* the names tried for the temporary file */

CsError csStartTrace(StateMachine* sm, int size, bool grouped) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (refuseNestedCall(sm, NESTED_CALL_MESSAGE("csStartTrace"))) {
        return CS_ERR_NESTED_CALL;
    }

    if (size < 1) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    Recorder* recorder = createRecorder((size_t)size, grouped, readMonotonicClock);

    if (recorder == NULL) {
        return CS_ERR_NO_MEMORY;
    }

    freeRecorder(&sm->m_recorder);
    sm->m_recorder = recorder;

    return CS_ERR_OK;
}

void csStopTrace(StateMachine* sm) {
    if (sm != NULL && !refuseNestedCall(sm, NESTED_CALL_MESSAGE("csStopTrace"))) {
        freeRecorder(&sm->m_recorder);
    }
}

/**
 * Compare two states by their IDs, for qsort.
 * @param a The address of the first state pointer.
 * @param b The address of the second one.
 * @return A negative number, 0 or a positive number.
 */
static int compareStates(const void* a, const void* b) {
    int first = (*(const State* const*)a)->m_id;
    int second = (*(const State* const*)b)->m_id;

    return (first > second) - (first < second);
}

/**
 * List the states of a machine, sorted by ID.
 * @param sm The state machine.
 * @return The states, to free, or NULL without memory.
 */
static const State** sortStates(const StateMachine* sm) {
    size_t count = 0;
    const State** states = (const State**)malloc(((size_t)getDictSize(sm->m_states) + 1) * sizeof(State*));

    if (states == NULL) {
        return NULL;
    }

    for (const NodeDict* node = sm->m_states->m_head; node != NULL; node = node->m_next) {
        states[count] = (const State*)node->m_data;
        count++;
    }

    qsort(states, count, sizeof(State*), compareStates);

    return states;
}

/**
 * Write a text between quotes, as JSON asks: UTF-8 as it is, quotes, backslashes and control characters escaped. A byte that is
 * not UTF-8, which only a name given by the program can have, becomes U+FFFD.
 * @param file The file.
 * @param text The text.
 */
static void writeText(FILE* file, const char* text) {
    static const char escaped[] = "\"\\\b\f\n\r\t";
    static const char letters[] = "\"\\bfnrt";
    size_t size = strlen(text);
    size_t length = 0;

    fputc('"', file);

    for (size_t i = 0; i < size; i += length) {
        const char* found = strchr(escaped, text[i]);
        length = getCharacterLength(text + i, size - i);

        if (length == 0) {
            fputs("\xEF\xBF\xBD", file);
            length = 1;
        } else if (found != NULL) {
            fprintf(file, "\\%c", letters[found - escaped]);
        } else if ((unsigned char)text[i] < 0x20) {
            fprintf(file, "\\u%04x", (unsigned int)(unsigned char)text[i]);
        } else {
            fwrite(text + i, 1, length, file);
        }
    }

    fputc('"', file);
}

/**
 * Write one end of a transition, as in a machine file.
 * @param file The file.
 * @param key The key.
 * @param id The state, its opposite, CS_INITIAL or CS_FINAL.
 */
static void writeEnd(FILE* file, const char* key, int id) {
    if (id == CS_INITIAL || id == CS_FINAL) {
        fprintf(file, ", \"%s\": \"inf\"", key);
    } else {
        fprintf(file, ", \"%s\": %d", key, id);
    }
}

/**
 * Write the beginning of the first line of a trace.
 * @param file The file.
 * @param recording What was recorded.
 */
static void writeHeader(FILE* file, const Recording* recording) {
    char date[32] = "";
    struct tm parts;

    if (gmtime_r(&recording->m_date, &parts) != NULL) {
        strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &parts);
    }

    fprintf(file, "{\"corstate_trace\": 1, \"date\": \"%s\", \"lost\": %" PRIu64 "%s, \"states\": [", date, recording->m_lostCount, recording->m_isGrouped ? "" : ", \"grouped\": false");
}

/**
 * Write the end of the first line, the machine.
 * @param file The file.
 * @param sm The state machine.
 * @param states Its states, sorted by ID.
 */
static void writeMachine(FILE* file, const StateMachine* sm, const State* const* states) {
    for (int i = 0; i < getDictSize(sm->m_states); i++) {
        fprintf(file, "%s{\"id\": %d", i > 0 ? ", " : "", states[i]->m_id);

        if (states[i]->m_parentId != CS_NO_ID) {
            fprintf(file, ", \"parent\": %d", states[i]->m_parentId);
        }

        fputc('}', file);
    }

    fputs("], \"transitions\": [", file);

    for (const NodeDict* node = sm->m_transitions->m_head; node != NULL; node = node->m_next) {
        const Transition* transition = (const Transition*)node->m_data;
        fprintf(file, "%s{\"id\": %d", node != sm->m_transitions->m_head ? ", " : "", transition->m_id);
        writeEnd(file, "id_in", transition->m_idIn);
        writeEnd(file, "id_out", transition->m_idOut);
        fputs(transition->m_interrupt ? ", \"interrupt\": true}" : "}", file);
    }
}

/**
 * Write the event of a blocked machine, with the message that csGetError gave at that moment. It is made again here, as a step
 * cannot keep a text of any length.
 * @param file The file.
 * @param sm The state machine.
 * @param id The blocked state, or CS_NO_ID.
 * @return Whether there was enough memory.
 */
static bool writeBlocked(FILE* file, const StateMachine* sm, int id) {
    const State* state = id != CS_NO_ID ? findState(sm, id) : NULL;
    int length = formatBlockedMessage(NULL, 0, state);
    char* message = length >= 0 ? (char*)malloc((size_t)length + 1) : NULL;

    if (message == NULL) {
        return false;
    }

    formatBlockedMessage(message, (size_t)length + 1, state);

    if (id != CS_NO_ID) {
        fprintf(file, "{\"error\": %d", id);
    } else {
        fputs("{\"error\": null", file);
    }

    fputs(", \"code\": \"BLOCKED\", \"message\": ", file);
    writeText(file, message);
    fputc('}', file);
    free(message);

    return true;
}

/**
 * Write an event.
 * @param file The file.
 * @param sm The state machine.
 * @param event The event.
 * @return Whether there was enough memory.
 */
static bool writeEvent(FILE* file, const StateMachine* sm, uint64_t event) {
    switch (getRecordType(event)) {
        case RECORD_START:
            fputs("{\"start\": true}", file);
            return true;
        case RECORD_TRANSITION:
            fprintf(file, "{\"transition\": %d}", getRecordId(event));
            return true;
        case RECORD_ENTER:
            fprintf(file, "{\"enter\": %d}", getRecordId(event));
            return true;
        case RECORD_INNER:
            fprintf(file, "{\"inner\": %d}", getRecordId(event));
            return true;
        case RECORD_END:
            fputs("{\"end\": true}", file);
            return true;
        case RECORD_ERROR:
            break;
    }

    return writeBlocked(file, sm, getRecordId(event));
}

/**
 * Write a trace. Until a check accepts the machine, nothing says that its IDs and its parents make sense, and no step can have
 * been recorded: the first line then has neither states nor transitions.
 * @param file The file.
 * @param sm The state machine.
 * @param recording What was recorded.
 * @return Whether there was enough memory. An error of writing is left to ferror.
 */
static bool writeTrace(FILE* file, const StateMachine* sm, const Recording* recording) {
    const State** states = sortStates(sm);
    bool isEnough = states != NULL;
    writeHeader(file, recording);

    if (isEnough && sm->m_known) {
        writeMachine(file, sm, states);
    } else {
        fputs("], \"transitions\": [", file);
    }

    fputs("]}\n", file);
    free(states);

    for (size_t i = 0; i < recording->m_stepCount && isEnough; i++) {
        const RecordedStep* step = &recording->m_steps[i];
        fprintf(file, "{\"t\": %" PRIu64 ", \"events\": [", step->m_time);

        for (size_t j = 0; j < step->m_eventCount && isEnough; j++) {
            fputs(j > 0 ? ", " : "", file);
            isEnough = writeEvent(file, sm, recording->m_events[step->m_firstEvent + j]);
        }

        fputc(']', file);

        if (step->m_count > 1) {
            fprintf(file, ", \"count\": %" PRIu64 ", \"last\": %" PRIu64 ", \"shortest\": %" PRIu64 ", \"longest\": %" PRIu64, step->m_count, step->m_last, step->m_shortest, step->m_longest);
        }

        fputs("}\n", file);
    }

    return isEnough;
}

/**
 * Create a file beside another one, with a name that no other file has.
 * @param path The path of the other file.
 * @param temporaryPath Receives the path. It needs 16 characters more than the other one.
 * @param size The size of temporaryPath.
 * @return The file, open for writing, or NULL.
 */
static FILE* createTemporaryFile(const char* path, char* temporaryPath, size_t size) {
    FILE* file = NULL;

    for (int i = 0; i < NAME_ATTEMPTS && file == NULL; i++) {
        errno = 0;
        snprintf(temporaryPath, size, "%s.%d.tmp", path, i);
        file = fopen(temporaryPath, "wx");

        if (file == NULL && errno != EEXIST) {
            return NULL;
        }
    }

    return file;
}

CsError csSaveTrace(const StateMachine* sm, const char* path) {
    if (sm == NULL || path == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (sm->m_recorder == NULL) {
        return CS_ERR_NO_TRACE;
    }

    char target[PATH_MAX];
    path = realpath(path, target) != NULL ? target : path;
    size_t size = strlen(path) + 16;
    char* temporaryPath = (char*)malloc(size);
    Recording* recording = temporaryPath != NULL ? copyRecorder(sm->m_recorder) : NULL;
    FILE* file = recording != NULL ? createTemporaryFile(path, temporaryPath, size) : NULL;
    CsError error = recording != NULL ? CS_ERR_FILE_NOT_WRITTEN : CS_ERR_NO_MEMORY;

    if (file != NULL) {
        bool isEnough = writeTrace(file, sm, recording);
        bool isWritten = ferror(file) == 0;
        isWritten = fclose(file) == 0 && isWritten;

        if (isEnough && isWritten && rename(temporaryPath, path) == 0) {
            error = CS_ERR_OK;
        } else {
            error = isEnough ? CS_ERR_FILE_NOT_WRITTEN : CS_ERR_NO_MEMORY;
            remove(temporaryPath);
        }
    }

    freeRecording(&recording);
    free(temporaryPath);

    return error;
}
