/*
 * File: trace.c
 * Created Date: Wednesday, December 23rd 2026, 2:40:00 pm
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
#include "machine/state_machine.h"
#include "report/report.h"
#include "trace/recorder.h"

#define NAME_ATTEMPTS 1000 /* the names tried for the temporary file */

cs_err_t cs_start_trace(cs_state_machine_t* sm, int size, bool grouped) {
    if (sm == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_start_trace"))) {
        return CS_ERR_NESTED_CALL;
    }

    if (size < 1) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    cs_recorder_t* recorder = cs_recorder_create((size_t)size, grouped, cs_recorder_read_monotonic_clock);

    if (recorder == NULL) {
        return CS_ERR_NO_MEMORY;
    }

    cs_recorder_free(&sm->recorder);
    sm->recorder = recorder;

    return CS_ERR_OK;
}

void cs_stop_trace(cs_state_machine_t* sm) {
    if (sm != NULL && !cs_state_machine_refuse_nested_call(sm, CS_STATE_MACHINE_NESTED_CALL_MESSAGE("cs_stop_trace"))) {
        cs_recorder_free(&sm->recorder);
    }
}

/**
 * Compare two states by their IDs, for qsort.
 * @param a The address of the first state pointer.
 * @param b The address of the second one.
 * @return A negative number, 0 or a positive number.
 */
static int compare_states(const void* a, const void* b) {
    int first = (*(const cs_state_t* const*)a)->id;
    int second = (*(const cs_state_t* const*)b)->id;

    return (first > second) - (first < second);
}

/**
 * List the states of a machine, sorted by ID.
 * @param sm The state machine.
 * @return The states, to free, or NULL without memory.
 */
static const cs_state_t** sort_states(const cs_state_machine_t* sm) {
    size_t count = 0;
    const cs_state_t** states = (const cs_state_t**)malloc(((size_t)cs_dictionary_get_size(sm->states) + 1) * sizeof(cs_state_t*));

    if (states == NULL) {
        return NULL;
    }

    for (const cs_node_dict_t* node = sm->states->head; node != NULL; node = node->next) {
        states[count] = (const cs_state_t*)node->data;
        count++;
    }

    qsort(states, count, sizeof(cs_state_t*), compare_states);

    return states;
}

/**
 * Write a text between quotes, as JSON asks: UTF-8 as it is, quotes, backslashes and control characters escaped. A byte that is
 * not UTF-8, which only a name given by the program can have, becomes U+FFFD.
 * @param file The file.
 * @param text The text.
 */
static void write_text(FILE* file, const char* text) {
    static const char escaped[] = "\"\\\b\f\n\r\t";
    static const char letters[] = "\"\\bfnrt";
    size_t size = strlen(text);
    size_t length = 0;

    fputc('"', file);

    for (size_t i = 0; i < size; i += length) {
        const char* found = strchr(escaped, text[i]);
        length = cs_content_get_character_length(text + i, size - i);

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
static void write_end(FILE* file, const char* key, int id) {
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
static void write_header(FILE* file, const cs_recording_t* recording) {
    char date[32] = "";
    struct tm parts;

    if (gmtime_r(&recording->date, &parts) != NULL) {
        strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &parts);
    }

    fprintf(file, "{\"corstate_trace\": 1, \"date\": \"%s\", \"lost\": %" PRIu64 "%s, \"states\": [", date, recording->lost_count, recording->is_grouped ? "" : ", \"grouped\": false");
}

/**
 * Write the end of the first line, the machine.
 * @param file The file.
 * @param sm The state machine.
 * @param states Its states, sorted by ID.
 */
static void write_machine(FILE* file, const cs_state_machine_t* sm, const cs_state_t* const* states) {
    for (int i = 0; i < cs_dictionary_get_size(sm->states); i++) {
        fprintf(file, "%s{\"id\": %d", i > 0 ? ", " : "", states[i]->id);

        if (states[i]->parent_id != CS_NO_ID) {
            fprintf(file, ", \"parent\": %d", states[i]->parent_id);
        }

        fputc('}', file);
    }

    fputs("], \"transitions\": [", file);

    for (const cs_node_dict_t* node = sm->transitions->head; node != NULL; node = node->next) {
        const cs_transition_t* transition = (const cs_transition_t*)node->data;
        fprintf(file, "%s{\"id\": %d", node != sm->transitions->head ? ", " : "", transition->id);
        write_end(file, "id_in", transition->id_in);
        write_end(file, "id_out", transition->id_out);
        fputs(transition->interrupt ? ", \"interrupt\": true}" : "}", file);
    }
}

/**
 * Write the event of a blocked machine, with the message that cs_get_error gave at that moment. It is made again here, as a step
 * cannot keep a text of any length.
 * @param file The file.
 * @param sm The state machine.
 * @param id The blocked state, or CS_NO_ID.
 * @return Whether there was enough memory.
 */
static bool write_blocked(FILE* file, const cs_state_machine_t* sm, int id) {
    const cs_state_t* state = id != CS_NO_ID ? cs_state_machine_find_state(sm, id) : NULL;
    int length = cs_report_format_blocked_message(NULL, 0, state);
    char* message = length >= 0 ? (char*)malloc((size_t)length + 1) : NULL;

    if (message == NULL) {
        return false;
    }

    cs_report_format_blocked_message(message, (size_t)length + 1, state);

    if (id != CS_NO_ID) {
        fprintf(file, "{\"error\": %d", id);
    } else {
        fputs("{\"error\": null", file);
    }

    fputs(", \"code\": \"BLOCKED\", \"message\": ", file);
    write_text(file, message);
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
static bool write_event(FILE* file, const cs_state_machine_t* sm, uint64_t event) {
    switch (cs_recorder_get_record_type(event)) {
        case RECORD_START:
            fputs("{\"start\": true}", file);
            return true;
        case RECORD_TRANSITION:
            fprintf(file, "{\"transition\": %d}", cs_recorder_get_record_id(event));
            return true;
        case RECORD_ENTER:
            fprintf(file, "{\"enter\": %d}", cs_recorder_get_record_id(event));
            return true;
        case RECORD_INNER:
            fprintf(file, "{\"inner\": %d}", cs_recorder_get_record_id(event));
            return true;
        case RECORD_END:
            fputs("{\"end\": true}", file);
            return true;
        case RECORD_ERROR:
            break;
    }

    return write_blocked(file, sm, cs_recorder_get_record_id(event));
}

/**
 * Write a trace. Until a check accepts the machine, nothing says that its IDs and its parents make sense, and no step can have
 * been recorded: the first line then has neither states nor transitions.
 * @param file The file.
 * @param sm The state machine.
 * @param recording What was recorded.
 * @return Whether there was enough memory. An error of writing is left to ferror.
 */
static bool write_trace(FILE* file, const cs_state_machine_t* sm, const cs_recording_t* recording) {
    const cs_state_t** states = sort_states(sm);
    bool is_enough = states != NULL;
    write_header(file, recording);

    if (is_enough && sm->known) {
        write_machine(file, sm, states);
    } else {
        fputs("], \"transitions\": [", file);
    }

    fputs("]}\n", file);
    free(states);

    for (size_t i = 0; i < recording->step_count && is_enough; i++) {
        const cs_recorded_step_t* step = &recording->steps[i];
        fprintf(file, "{\"t\": %" PRIu64 ", \"events\": [", step->time);

        for (size_t j = 0; j < step->event_count && is_enough; j++) {
            fputs(j > 0 ? ", " : "", file);
            is_enough = write_event(file, sm, recording->events[step->first_event + j]);
        }

        fputc(']', file);

        if (step->count > 1) {
            fprintf(file, ", \"count\": %" PRIu64 ", \"last\": %" PRIu64 ", \"shortest\": %" PRIu64 ", \"longest\": %" PRIu64, step->count, step->last, step->shortest, step->longest);
        }

        fputs("}\n", file);
    }

    return is_enough;
}

/**
 * Create a file beside another one, with a name that no other file has.
 * @param path The path of the other file.
 * @param temporary_path Receives the path. It needs 16 characters more than the other one.
 * @param size The size of temporary_path.
 * @return The file, open for writing, or NULL.
 */
static FILE* create_temporary_file(const char* path, char* temporary_path, size_t size) {
    FILE* file = NULL;

    for (int i = 0; i < NAME_ATTEMPTS && file == NULL; i++) {
        errno = 0;
        snprintf(temporary_path, size, "%s.%d.tmp", path, i);
        file = fopen(temporary_path, "wx");

        if (file == NULL && errno != EEXIST) {
            return NULL;
        }
    }

    return file;
}

cs_err_t cs_save_trace(const cs_state_machine_t* sm, const char* path) {
    if (sm == NULL || path == NULL) {
        return CS_ERR_INVALID_ARGUMENT;
    }

    if (sm->recorder == NULL) {
        return CS_ERR_NO_TRACE;
    }

    char target[PATH_MAX];
    path = realpath(path, target) != NULL ? target : path;
    size_t size = strlen(path) + 16;
    char* temporary_path = (char*)malloc(size);
    cs_recording_t* recording = temporary_path != NULL ? cs_recorder_copy(sm->recorder) : NULL;
    FILE* file = recording != NULL ? create_temporary_file(path, temporary_path, size) : NULL;
    cs_err_t error = recording != NULL ? CS_ERR_FILE_NOT_WRITTEN : CS_ERR_NO_MEMORY;

    if (file != NULL) {
        bool is_enough = write_trace(file, sm, recording);
        bool is_written = ferror(file) == 0;
        is_written = fclose(file) == 0 && is_written;

        if (is_enough && is_written && rename(temporary_path, path) == 0) {
            error = CS_ERR_OK;
        } else {
            error = is_enough ? CS_ERR_FILE_NOT_WRITTEN : CS_ERR_NO_MEMORY;
            remove(temporary_path);
        }
    }

    cs_recorder_free_recording(&recording);
    free(temporary_path);

    return error;
}
