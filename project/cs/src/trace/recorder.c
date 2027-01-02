/*
 * File: recorder.c
 * Created Date: Wednesday, December 23rd 2026, 2:10:00 pm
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
 * the Free Software Foundation, version 3.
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

#include "trace/recorder.h"

#include <stdatomic.h>
#include <stdlib.h>

#define COPY_COUNT 64 /* the published copies of the state: a power of two, so that they stay in turn when the version goes back to 0 */

/* A number that one thread writes and that others read. docs/ARCHITECTURE.md, "The trace", explains the order of the writes. */
typedef _Atomic uint64_t word_t;

/* A step in the ring. The count and the three last values of the newest one are in the state of the recorder. */
typedef struct {
    word_t first_event;
    word_t steps_before; /* the number of steps before it, kept or not */
    word_t time;
    word_t last;
    word_t shortest;
    word_t longest;
} cell_t;

/* The state of a recorder. Cells and events are numbered from the first ever, and are in the rings at their number modulo the
 * length of the ring. */
typedef enum {
    FIRST_CELL, /* the oldest step kept */
    NEXT_CELL,
    FIRST_EVENT, /* the first event of the oldest step kept */
    NEXT_EVENT,
    STEP_COUNT, /* the steps recorded, kept or not */
    LAST,       /* these three are for the newest step */
    SHORTEST,
    LONGEST,
    FIELD_COUNT
} state_field_t;

/* The rings have a place for the step that is running beside all those that the state keeps, so nothing that the published state
 * keeps is ever written again. */
struct cs_recorder {
    size_t size; /* the number of events that the state may keep */
    bool is_grouped;
    time_t date;
    cs_clock_t clock;
    uint64_t origin;
    uint64_t state[FIELD_COUNT]; /* for the thread that steps the machine only, as the two lines below */
    uint64_t running_time;
    size_t running_count;                      /* it goes on past size, although nothing more is written */
    word_t version;                            /* the newest published copy of the state is at this number modulo COPY_COUNT */
    word_t published[COPY_COUNT][FIELD_COUNT]; /* written in turn, so each one stays as it is during the next COPY_COUNT - 1 steps */
    size_t cell_count;                         /* size + 1 */
    cell_t* cells;
    size_t event_count; /* 2 * size */
    word_t* events;
};

/**
 * Write a word so that a thread that reads it also sees every word written before it.
 * @param word The word.
 * @param value The value.
 */
static void publish(word_t* word, uint64_t value) { atomic_store_explicit(word, value, memory_order_release); }

/**
 * Read a word, and see every word written before it.
 * @param word The word.
 * @return The value.
 */
static uint64_t consult(const word_t* word) { return atomic_load_explicit(word, memory_order_acquire); }

/**
 * Get the place of a cell.
 * @param recorder The recorder.
 * @param number The number of the cell.
 * @return The cell.
 */
static cell_t* find_cell(const cs_recorder_t* recorder, uint64_t number) { return &recorder->cells[number % recorder->cell_count]; }

/**
 * Get the place of an event.
 * @param recorder The recorder.
 * @param number The number of the event.
 * @return The event.
 */
static word_t* find_event(const cs_recorder_t* recorder, uint64_t number) { return &recorder->events[number % recorder->event_count]; }

uint64_t cs_recorder_read_monotonic_clock(void) {
    struct timespec now = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (uint64_t)now.tv_sec * 1000000000U + (uint64_t)now.tv_nsec;
}

/**
 * Publish the state: write the oldest copy, then tell to read it. So a reader always finds a complete copy, even when this
 * thread is stopped in the middle.
 * @param recorder The recorder.
 */
static void publish_state(cs_recorder_t* recorder) {
    uint64_t version = consult(&recorder->version) + 1;

    for (int i = 0; i < FIELD_COUNT; i++) {
        publish(&recorder->published[version % COPY_COUNT][i], recorder->state[i]);
    }

    publish(&recorder->version, version);
}

/**
 * Write every word of a recorder. The writes are atomic so that the compiler cannot ask the system for memory full of zeros,
 * which would be given only when it is used.
 * @param recorder The recorder.
 */
static void touch_memory(cs_recorder_t* recorder) {
    for (size_t i = 0; i < recorder->cell_count; i++) {
        cell_t* cell = &recorder->cells[i];
        word_t* words[] = {&cell->first_event, &cell->steps_before, &cell->time, &cell->last, &cell->shortest, &cell->longest};

        for (size_t j = 0; j < sizeof(words) / sizeof(words[0]); j++) {
            publish(words[j], 0);
        }
    }

    for (size_t i = 0; i < recorder->event_count; i++) {
        publish(&recorder->events[i], 0);
    }

    for (int i = 0; i < COPY_COUNT; i++) {
        for (int j = 0; j < FIELD_COUNT; j++) {
            publish(&recorder->published[i][j], 0);
        }
    }
}

cs_recorder_t* cs_recorder_create(size_t size, bool is_grouped, cs_clock_t clock) {
    cs_recorder_t* recorder = size < SIZE_MAX / sizeof(cell_t) ? (cs_recorder_t*)calloc(1, sizeof(cs_recorder_t)) : NULL;

    if (recorder == NULL) {
        return NULL;
    }

    recorder->size = size;
    recorder->is_grouped = is_grouped;
    recorder->clock = clock;
    recorder->cell_count = size + 1;
    recorder->event_count = 2 * size;
    recorder->cells = (cell_t*)malloc(recorder->cell_count * sizeof(cell_t));
    recorder->events = (word_t*)malloc(recorder->event_count * sizeof(word_t));

    if (recorder->cells == NULL || recorder->events == NULL) {
        cs_recorder_free(&recorder);

        return NULL;
    }

    touch_memory(recorder);
    publish_state(recorder);
    recorder->date = time(NULL);
    recorder->origin = clock();

    return recorder;
}

void cs_recorder_free(cs_recorder_t** recorder) {
    if (*recorder != NULL) {
        free((*recorder)->cells);
        free((*recorder)->events);
        free(*recorder);
        *recorder = NULL;
    }
}

void cs_recorder_empty(cs_recorder_t* recorder) {
    recorder->state[FIRST_CELL] = recorder->state[NEXT_CELL];
    recorder->state[FIRST_EVENT] = recorder->state[NEXT_EVENT];
    recorder->state[STEP_COUNT] = 0;
    publish_state(recorder);
}

void cs_recorder_begin_recorded_step(cs_recorder_t* recorder, bool is_first) {
    recorder->running_count = 0;
    recorder->running_time = (recorder->clock() - recorder->origin) / 1000;

    if (is_first) {
        cs_recorder_record_event(recorder, RECORD_START, 0);
    }
}

void cs_recorder_record_event(cs_recorder_t* recorder, cs_record_type_t type, int id) {
    if (recorder->running_count < recorder->size) {
        publish(find_event(recorder, recorder->state[NEXT_EVENT] + recorder->running_count), (uint64_t)type << 32 | (uint32_t)id);
    }

    recorder->running_count++;
}

/**
 * Check whether the step that is running did the same as the one before it, which is always the newest one kept.
 * @param recorder The recorder.
 * @return Whether it did.
 */
static bool is_repeated(const cs_recorder_t* recorder) {
    const uint64_t* state = recorder->state;

    if (state[FIRST_CELL] == state[NEXT_CELL]) {
        return false;
    }

    uint64_t first_event = consult(&find_cell(recorder, state[NEXT_CELL] - 1)->first_event);

    if (state[NEXT_EVENT] - first_event != recorder->running_count) {
        return false;
    }

    for (size_t i = 0; i < recorder->running_count; i++) {
        if (consult(find_event(recorder, first_event + i)) != consult(find_event(recorder, state[NEXT_EVENT] + i))) {
            return false;
        }
    }

    return true;
}

/**
 * Count the step that is running with the newest one kept (T5).
 * @param recorder The recorder.
 */
static void count_step(cs_recorder_t* recorder) {
    uint64_t* state = recorder->state;
    uint64_t interval = recorder->running_time - state[LAST];
    bool is_second = state[STEP_COUNT] - consult(&find_cell(recorder, state[NEXT_CELL] - 1)->steps_before) == 1;

    state[SHORTEST] = is_second || interval < state[SHORTEST] ? interval : state[SHORTEST];
    state[LONGEST] = is_second || interval > state[LONGEST] ? interval : state[LONGEST];
    state[LAST] = recorder->running_time;
}

/**
 * Drop the oldest steps, until there is room for the one that is running, or none is left (T4).
 * @param recorder The recorder.
 */
static void make_room(cs_recorder_t* recorder) {
    uint64_t* state = recorder->state;

    while (state[FIRST_CELL] < state[NEXT_CELL] && state[NEXT_EVENT] - state[FIRST_EVENT] + recorder->running_count > recorder->size) {
        state[FIRST_CELL]++;
        state[FIRST_EVENT] = state[FIRST_CELL] < state[NEXT_CELL] ? consult(&find_cell(recorder, state[FIRST_CELL])->first_event) : state[NEXT_EVENT];
    }
}

/**
 * Keep the step that is running, whose events are already in their place, as the newest one. The values of the one before it,
 * which will not change any more, go to its cell.
 * @param recorder The recorder.
 */
static void keep_step(cs_recorder_t* recorder) {
    uint64_t* state = recorder->state;
    cell_t* cell = find_cell(recorder, state[NEXT_CELL]);

    if (state[FIRST_CELL] < state[NEXT_CELL]) {
        cell_t* before = find_cell(recorder, state[NEXT_CELL] - 1);
        publish(&before->last, state[LAST]);
        publish(&before->shortest, state[SHORTEST]);
        publish(&before->longest, state[LONGEST]);
    }

    publish(&cell->first_event, state[NEXT_EVENT]);
    publish(&cell->steps_before, state[STEP_COUNT]);
    publish(&cell->time, recorder->running_time);
    state[NEXT_CELL]++;
    state[NEXT_EVENT] += recorder->running_count;
    state[LAST] = recorder->running_time;
    state[SHORTEST] = 0;
    state[LONGEST] = 0;
}

void cs_recorder_end_recorded_step(cs_recorder_t* recorder) {
    if (recorder->running_count == 0) {
        return;
    }

    if (recorder->is_grouped && is_repeated(recorder)) {
        count_step(recorder);
    } else {
        make_room(recorder);

        if (recorder->running_count <= recorder->size) {
            keep_step(recorder);
        }
    }

    recorder->state[STEP_COUNT]++;
    publish_state(recorder);
}

/**
 * Read the published state, as it was when this began. It is read again only when COPY_COUNT - 1 others or more were published
 * meanwhile, never because the thread that publishes is stopped: the next one is written over the copy that was read, and may be
 * partly there before its version is.
 * @param recorder The recorder.
 * @param state Receives the state.
 */
static void read_state(const cs_recorder_t* recorder, uint64_t state[FIELD_COUNT]) {
    uint64_t version = 0;

    do {
        version = consult(&recorder->version);

        for (int i = 0; i < FIELD_COUNT; i++) {
            state[i] = consult(&recorder->published[version % COPY_COUNT][i]);
        }
    } while (consult(&recorder->version) - version >= COPY_COUNT - 1);
}

/**
 * Copy the steps and the events of a state, as they are in the rings: those dropped meanwhile may be anything.
 * @param recorder The recorder.
 * @param state The state.
 * @param recording Receives them.
 */
static void copy_rings(const cs_recorder_t* recorder, const uint64_t state[FIELD_COUNT], cs_recording_t* recording) {
    recording->step_count = (size_t)(state[NEXT_CELL] - state[FIRST_CELL]);

    for (size_t i = 0; i < recording->step_count; i++) {
        const cell_t* cell = find_cell(recorder, state[FIRST_CELL] + i);
        cs_recorded_step_t* step = &recording->steps[i];
        step->first_event = (size_t)(consult(&cell->first_event) - state[FIRST_EVENT]);
        step->count = consult(&cell->steps_before);
        step->time = consult(&cell->time);
        step->last = consult(&cell->last);
        step->shortest = consult(&cell->shortest);
        step->longest = consult(&cell->longest);
    }

    for (uint64_t i = state[FIRST_EVENT]; i < state[NEXT_EVENT]; i++) {
        recording->events[i - state[FIRST_EVENT]] = consult(find_event(recorder, i));
    }
}

/**
 * Take out the oldest steps of a copy, then work out the lengths and the counts of the others: each step ends where the next one
 * begins, and the newest one where the state ends.
 * @param recording The copy.
 * @param state The state it was made from.
 * @param dropped_count The number of steps to take out, less than there are, unless there is none.
 */
static void arrange_steps(cs_recording_t* recording, const uint64_t state[FIELD_COUNT], size_t dropped_count) {
    recording->step_count -= dropped_count;
    recording->lost_count = state[STEP_COUNT];

    for (size_t i = 0; i < recording->step_count; i++) {
        recording->steps[i] = recording->steps[i + dropped_count];
    }

    if (recording->step_count > 0) {
        cs_recorded_step_t* newest = &recording->steps[recording->step_count - 1];
        newest->last = state[LAST];
        newest->shortest = state[SHORTEST];
        newest->longest = state[LONGEST];
        recording->lost_count = recording->steps[0].count;
    }

    for (size_t i = 0; i < recording->step_count; i++) {
        bool is_newest = i + 1 == recording->step_count;
        cs_recorded_step_t* step = &recording->steps[i];
        step->event_count = (is_newest ? (size_t)(state[NEXT_EVENT] - state[FIRST_EVENT]) : step[1].first_event) - step->first_event;
        step->count = (is_newest ? state[STEP_COUNT] : step[1].count) - step->count;
    }
}

cs_recording_t* cs_recorder_copy(const cs_recorder_t* recorder) {
    cs_recording_t* recording = (cs_recording_t*)calloc(1, sizeof(cs_recording_t));

    if (recording == NULL) {
        return NULL;
    }

    recording->date = recorder->date;
    recording->is_grouped = recorder->is_grouped;
    recording->steps = recorder->size <= SIZE_MAX / sizeof(cs_recorded_step_t) ? (cs_recorded_step_t*)malloc(recorder->size * sizeof(cs_recorded_step_t)) : NULL;
    recording->events = (uint64_t*)malloc(recorder->size * sizeof(uint64_t));

    if (recording->steps == NULL || recording->events == NULL) {
        cs_recorder_free_recording(&recording);

        return NULL;
    }

    uint64_t state[FIELD_COUNT];
    uint64_t later[FIELD_COUNT];

    do {
        read_state(recorder, state);
        copy_rings(recorder, state, recording);
        read_state(recorder, later);
    } while (state[FIRST_CELL] < state[NEXT_CELL] && later[FIRST_CELL] >= state[NEXT_CELL]);

    arrange_steps(recording, state, recording->step_count > 0 ? (size_t)(later[FIRST_CELL] - state[FIRST_CELL]) : 0);

    return recording;
}

void cs_recorder_free_recording(cs_recording_t** recording) {
    if (*recording != NULL) {
        free((*recording)->steps);
        free((*recording)->events);
        free(*recording);
        *recording = NULL;
    }
}

cs_record_type_t cs_recorder_get_record_type(uint64_t event) { return (cs_record_type_t)(event >> 32); }

int cs_recorder_get_record_id(uint64_t event) { return (int)(uint32_t)event; }
