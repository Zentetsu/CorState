/*
 * File: recorder.c
 * Created Date: Wednesday, December 23rd 2026, 2:10:00 pm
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

#include "trace/recorder.h"

#include <stdatomic.h>
#include <stdlib.h>

/* A number that one thread writes and that others read. docs/ARCHITECTURE.md, "The trace", explains the order of the writes. */
typedef _Atomic uint64_t Word;

/* A step in the ring. The count and the three last values of the newest one are in the state of the recorder. */
typedef struct Cell {
    Word m_firstEvent;
    Word m_stepsBefore; /* the number of steps before it, kept or not */
    Word m_time;
    Word m_last;
    Word m_shortest;
    Word m_longest;
} Cell;

/* The state of a recorder. Cells and events are numbered from the first ever, and are in the rings at their number modulo the
 * length of the ring. */
typedef enum StateField {
    FIRST_CELL, /* the oldest step kept */
    NEXT_CELL,
    FIRST_EVENT, /* the first event of the oldest step kept */
    NEXT_EVENT,
    STEP_COUNT, /* the steps recorded, kept or not */
    LAST,       /* these three are for the newest step */
    SHORTEST,
    LONGEST,
    FIELD_COUNT
} StateField;

/* The rings have a place for the step that is running beside all those that the state keeps, so nothing that the published state
 * keeps is ever written again. */
struct Recorder {
    size_t m_size; /* the number of events that the state may keep */
    bool m_isGrouped;
    time_t m_date;
    Clock m_clock;
    uint64_t m_origin;
    uint64_t m_state[FIELD_COUNT]; /* for the thread that steps the machine only, as the two lines below */
    uint64_t m_runningTime;
    size_t m_runningCount; /* it goes on past m_size, although nothing more is written */
    Word m_version;        /* the published copy of the state is the one of its last bit */
    Word m_published[2][FIELD_COUNT];
    size_t m_cellCount; /* m_size + 1 */
    Cell* m_cells;
    size_t m_eventCount; /* 2 * m_size */
    Word* m_events;
};

/**
 * Write a word so that a thread that reads it also sees every word written before it.
 * @param word The word.
 * @param value The value.
 */
static void publish(Word* word, uint64_t value) { atomic_store_explicit(word, value, memory_order_release); }

/**
 * Read a word, and see every word written before it.
 * @param word The word.
 * @return The value.
 */
static uint64_t consult(const Word* word) { return atomic_load_explicit(word, memory_order_acquire); }

/**
 * Get the place of a cell.
 * @param recorder The recorder.
 * @param number The number of the cell.
 * @return The cell.
 */
static Cell* findCell(const Recorder* recorder, uint64_t number) { return &recorder->m_cells[number % recorder->m_cellCount]; }

/**
 * Get the place of an event.
 * @param recorder The recorder.
 * @param number The number of the event.
 * @return The event.
 */
static Word* findEvent(const Recorder* recorder, uint64_t number) { return &recorder->m_events[number % recorder->m_eventCount]; }

uint64_t readMonotonicClock(void) {
    struct timespec now = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &now);

    return (uint64_t)now.tv_sec * 1000000000U + (uint64_t)now.tv_nsec;
}

/**
 * Publish the state: write the copy that nobody is told to read, then tell to read it. So a reader always finds a complete
 * copy, even when this thread is stopped in the middle.
 * @param recorder The recorder.
 */
static void publishState(Recorder* recorder) {
    uint64_t version = consult(&recorder->m_version) + 1;

    for (int i = 0; i < FIELD_COUNT; i++) {
        publish(&recorder->m_published[version % 2][i], recorder->m_state[i]);
    }

    publish(&recorder->m_version, version);
}

/**
 * Write every word of a recorder. The writes are atomic so that the compiler cannot ask the system for memory full of zeros,
 * which would be given only when it is used.
 * @param recorder The recorder.
 */
static void touchMemory(Recorder* recorder) {
    for (size_t i = 0; i < recorder->m_cellCount; i++) {
        Cell* cell = &recorder->m_cells[i];
        Word* words[] = {&cell->m_firstEvent, &cell->m_stepsBefore, &cell->m_time, &cell->m_last, &cell->m_shortest, &cell->m_longest};

        for (size_t j = 0; j < sizeof(words) / sizeof(words[0]); j++) {
            publish(words[j], 0);
        }
    }

    for (size_t i = 0; i < recorder->m_eventCount; i++) {
        publish(&recorder->m_events[i], 0);
    }
}

Recorder* createRecorder(size_t size, bool isGrouped, Clock clock) {
    Recorder* recorder = size < SIZE_MAX / sizeof(Cell) ? (Recorder*)calloc(1, sizeof(Recorder)) : NULL;

    if (recorder == NULL) {
        return NULL;
    }

    recorder->m_size = size;
    recorder->m_isGrouped = isGrouped;
    recorder->m_clock = clock;
    recorder->m_cellCount = size + 1;
    recorder->m_eventCount = 2 * size;
    recorder->m_cells = (Cell*)malloc(recorder->m_cellCount * sizeof(Cell));
    recorder->m_events = (Word*)malloc(recorder->m_eventCount * sizeof(Word));

    if (recorder->m_cells == NULL || recorder->m_events == NULL) {
        freeRecorder(&recorder);

        return NULL;
    }

    touchMemory(recorder);
    publishState(recorder);
    recorder->m_date = time(NULL);
    recorder->m_origin = clock();

    return recorder;
}

void freeRecorder(Recorder** recorder) {
    if (*recorder != NULL) {
        free((*recorder)->m_cells);
        free((*recorder)->m_events);
        free(*recorder);
        *recorder = NULL;
    }
}

void emptyRecorder(Recorder* recorder) {
    recorder->m_state[FIRST_CELL] = recorder->m_state[NEXT_CELL];
    recorder->m_state[FIRST_EVENT] = recorder->m_state[NEXT_EVENT];
    recorder->m_state[STEP_COUNT] = 0;
    publishState(recorder);
}

void beginRecordedStep(Recorder* recorder, bool isFirst) {
    recorder->m_runningCount = 0;
    recorder->m_runningTime = (recorder->m_clock() - recorder->m_origin) / 1000;

    if (isFirst) {
        recordEvent(recorder, RECORD_START, 0);
    }
}

void recordEvent(Recorder* recorder, RecordType type, int id) {
    if (recorder->m_runningCount < recorder->m_size) {
        publish(findEvent(recorder, recorder->m_state[NEXT_EVENT] + recorder->m_runningCount), (uint64_t)type << 32 | (uint32_t)id);
    }

    recorder->m_runningCount++;
}

/**
 * Check whether the step that is running did the same as the one before it, which is always the newest one kept.
 * @param recorder The recorder.
 * @return Whether it did.
 */
static bool isRepeated(const Recorder* recorder) {
    const uint64_t* state = recorder->m_state;

    if (state[FIRST_CELL] == state[NEXT_CELL]) {
        return false;
    }

    uint64_t firstEvent = consult(&findCell(recorder, state[NEXT_CELL] - 1)->m_firstEvent);

    if (state[NEXT_EVENT] - firstEvent != recorder->m_runningCount) {
        return false;
    }

    for (size_t i = 0; i < recorder->m_runningCount; i++) {
        if (consult(findEvent(recorder, firstEvent + i)) != consult(findEvent(recorder, state[NEXT_EVENT] + i))) {
            return false;
        }
    }

    return true;
}

/**
 * Count the step that is running with the newest one kept (T5).
 * @param recorder The recorder.
 */
static void countStep(Recorder* recorder) {
    uint64_t* state = recorder->m_state;
    uint64_t interval = recorder->m_runningTime - state[LAST];
    bool isSecond = state[STEP_COUNT] - consult(&findCell(recorder, state[NEXT_CELL] - 1)->m_stepsBefore) == 1;

    state[SHORTEST] = isSecond || interval < state[SHORTEST] ? interval : state[SHORTEST];
    state[LONGEST] = isSecond || interval > state[LONGEST] ? interval : state[LONGEST];
    state[LAST] = recorder->m_runningTime;
}

/**
 * Drop the oldest steps, until there is room for the one that is running, or none is left (T4).
 * @param recorder The recorder.
 */
static void makeRoom(Recorder* recorder) {
    uint64_t* state = recorder->m_state;

    while (state[FIRST_CELL] < state[NEXT_CELL] && state[NEXT_EVENT] - state[FIRST_EVENT] + recorder->m_runningCount > recorder->m_size) {
        state[FIRST_CELL]++;
        state[FIRST_EVENT] = state[FIRST_CELL] < state[NEXT_CELL] ? consult(&findCell(recorder, state[FIRST_CELL])->m_firstEvent) : state[NEXT_EVENT];
    }
}

/**
 * Keep the step that is running, whose events are already in their place, as the newest one. The values of the one before it,
 * which will not change any more, go to its cell.
 * @param recorder The recorder.
 */
static void keepStep(Recorder* recorder) {
    uint64_t* state = recorder->m_state;
    Cell* cell = findCell(recorder, state[NEXT_CELL]);

    if (state[FIRST_CELL] < state[NEXT_CELL]) {
        Cell* before = findCell(recorder, state[NEXT_CELL] - 1);
        publish(&before->m_last, state[LAST]);
        publish(&before->m_shortest, state[SHORTEST]);
        publish(&before->m_longest, state[LONGEST]);
    }

    publish(&cell->m_firstEvent, state[NEXT_EVENT]);
    publish(&cell->m_stepsBefore, state[STEP_COUNT]);
    publish(&cell->m_time, recorder->m_runningTime);
    state[NEXT_CELL]++;
    state[NEXT_EVENT] += recorder->m_runningCount;
    state[LAST] = recorder->m_runningTime;
    state[SHORTEST] = 0;
    state[LONGEST] = 0;
}

void endRecordedStep(Recorder* recorder) {
    if (recorder->m_runningCount == 0) {
        return;
    }

    if (recorder->m_isGrouped && isRepeated(recorder)) {
        countStep(recorder);
    } else {
        makeRoom(recorder);

        if (recorder->m_runningCount <= recorder->m_size) {
            keepStep(recorder);
        }
    }

    recorder->m_state[STEP_COUNT]++;
    publishState(recorder);
}

/**
 * Read the published state. It is read again only when another one was published meanwhile, never because the thread that
 * publishes is stopped.
 * @param recorder The recorder.
 * @param state Receives the state.
 */
static void readState(const Recorder* recorder, uint64_t state[FIELD_COUNT]) {
    uint64_t version = 0;

    do {
        version = consult(&recorder->m_version);

        for (int i = 0; i < FIELD_COUNT; i++) {
            state[i] = consult(&recorder->m_published[version % 2][i]);
        }
    } while (consult(&recorder->m_version) != version);
}

/**
 * Copy the steps and the events of a state, as they are in the rings: those dropped meanwhile may be anything.
 * @param recorder The recorder.
 * @param state The state.
 * @param recording Receives them.
 */
static void copyRings(const Recorder* recorder, const uint64_t state[FIELD_COUNT], Recording* recording) {
    recording->m_stepCount = (size_t)(state[NEXT_CELL] - state[FIRST_CELL]);

    for (size_t i = 0; i < recording->m_stepCount; i++) {
        const Cell* cell = findCell(recorder, state[FIRST_CELL] + i);
        RecordedStep* step = &recording->m_steps[i];
        step->m_firstEvent = (size_t)(consult(&cell->m_firstEvent) - state[FIRST_EVENT]);
        step->m_count = consult(&cell->m_stepsBefore);
        step->m_time = consult(&cell->m_time);
        step->m_last = consult(&cell->m_last);
        step->m_shortest = consult(&cell->m_shortest);
        step->m_longest = consult(&cell->m_longest);
    }

    for (uint64_t i = state[FIRST_EVENT]; i < state[NEXT_EVENT]; i++) {
        recording->m_events[i - state[FIRST_EVENT]] = consult(findEvent(recorder, i));
    }
}

/**
 * Take out the oldest steps of a copy, then work out the lengths and the counts of the others: each step ends where the next one
 * begins, and the newest one where the state ends.
 * @param recording The copy.
 * @param state The state it was made from.
 * @param droppedCount The number of steps to take out, less than there are, unless there is none.
 */
static void arrangeSteps(Recording* recording, const uint64_t state[FIELD_COUNT], size_t droppedCount) {
    recording->m_stepCount -= droppedCount;
    recording->m_lostCount = state[STEP_COUNT];

    for (size_t i = 0; i < recording->m_stepCount; i++) {
        recording->m_steps[i] = recording->m_steps[i + droppedCount];
    }

    if (recording->m_stepCount > 0) {
        RecordedStep* newest = &recording->m_steps[recording->m_stepCount - 1];
        newest->m_last = state[LAST];
        newest->m_shortest = state[SHORTEST];
        newest->m_longest = state[LONGEST];
        recording->m_lostCount = recording->m_steps[0].m_count;
    }

    for (size_t i = 0; i < recording->m_stepCount; i++) {
        bool isNewest = i + 1 == recording->m_stepCount;
        RecordedStep* step = &recording->m_steps[i];
        step->m_eventCount = (isNewest ? (size_t)(state[NEXT_EVENT] - state[FIRST_EVENT]) : step[1].m_firstEvent) - step->m_firstEvent;
        step->m_count = (isNewest ? state[STEP_COUNT] : step[1].m_count) - step->m_count;
    }
}

Recording* copyRecorder(const Recorder* recorder) {
    Recording* recording = (Recording*)calloc(1, sizeof(Recording));

    if (recording == NULL) {
        return NULL;
    }

    recording->m_date = recorder->m_date;
    recording->m_isGrouped = recorder->m_isGrouped;
    recording->m_steps = recorder->m_size <= SIZE_MAX / sizeof(RecordedStep) ? (RecordedStep*)malloc(recorder->m_size * sizeof(RecordedStep)) : NULL;
    recording->m_events = (uint64_t*)malloc(recorder->m_size * sizeof(uint64_t));

    if (recording->m_steps == NULL || recording->m_events == NULL) {
        freeRecording(&recording);

        return NULL;
    }

    uint64_t state[FIELD_COUNT];
    uint64_t later[FIELD_COUNT];

    do {
        readState(recorder, state);
        copyRings(recorder, state, recording);
        readState(recorder, later);
    } while (state[FIRST_CELL] < state[NEXT_CELL] && later[FIRST_CELL] >= state[NEXT_CELL]);

    arrangeSteps(recording, state, recording->m_stepCount > 0 ? (size_t)(later[FIRST_CELL] - state[FIRST_CELL]) : 0);

    return recording;
}

void freeRecording(Recording** recording) {
    if (*recording != NULL) {
        free((*recording)->m_steps);
        free((*recording)->m_events);
        free(*recording);
        *recording = NULL;
    }
}

RecordType getRecordType(uint64_t event) { return (RecordType)(event >> 32); }

int getRecordId(uint64_t event) { return (int)(uint32_t)event; }
