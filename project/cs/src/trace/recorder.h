/*
 * File: recorder.h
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

#ifndef RECORDER_H
#define RECORDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

/* Where the steps of a machine are kept (T1 to T11). It knows nothing of the machine, nor of the file. The thread that steps
 * the machine is the only one that changes a recorder. Any thread may copy it at the same time (T7). */
typedef struct Recorder Recorder;

/* Gives a time in nanoseconds, that never goes back. */
typedef uint64_t (*Clock)(void);

/* What an event is in the file. */
typedef enum RecordType {
    RECORD_START,      /* the mark of a new run (T6) */
    RECORD_TRANSITION, /* with the ID of the transition */
    RECORD_ENTER,      /* with the ID of the state */
    RECORD_INNER,      /* with the ID of the encapsulating state */
    RECORD_END,
    RECORD_ERROR /* with the ID of the blocked state, or CS_NO_ID */
} RecordType;

/* One step that is kept, or several that did the same (T5). Times are in microseconds. */
typedef struct RecordedStep {
    size_t m_firstEvent; /* its place in the events of the recording */
    size_t m_eventCount;
    uint64_t m_count; /* the number of steps */
    uint64_t m_time;
    uint64_t m_last;
    uint64_t m_shortest;
    uint64_t m_longest;
} RecordedStep;

/* What a recorder kept, at the moment of a copy. */
typedef struct Recording {
    time_t m_date; /* when the trace was turned on */
    bool m_isGrouped;
    uint64_t m_lostCount; /* the number of steps dropped (T4) */
    size_t m_stepCount;
    RecordedStep* m_steps;
    uint64_t* m_events; /* read with getRecordType and getRecordId */
} Recording;

/**
 * Get the time of the system, from a clock that never goes back (T8).
 * @return The time in nanoseconds.
 */
uint64_t readMonotonicClock(void);

/**
 * Create a recorder, with all the memory it will ever use (T2). The memory is written once, so that the system really gives
 * it now and not during a step.
 * @param size The number of events it can keep, 1 at least.
 * @param isGrouped Whether a step equal to the one before it is only counted (T5, T11).
 * @param clock The clock that gives the times. The time 0 is now.
 * @return The recorder, or NULL without memory.
 */
Recorder* createRecorder(size_t size, bool isGrouped, Clock clock);

/**
 * Free a recorder.
 * @param recorder The address of the recorder pointer, set to NULL.
 */
void freeRecorder(Recorder** recorder);

/**
 * Forget every step, kept or lost (T9). The date and the time 0 stay.
 * @param recorder The recorder.
 */
void emptyRecorder(Recorder* recorder);

/**
 * Begin a step, whose time is now (T8). It is kept apart until its end.
 * @param recorder The recorder.
 * @param isFirst Whether it is the first step of a run, which gets a mark (T6).
 */
void beginRecordedStep(Recorder* recorder, bool isFirst);

/**
 * Add an event to the step that is running.
 * @param recorder The recorder.
 * @param type The type of the event.
 * @param id The ID that goes with it. Two events are equal when the type and the ID are.
 */
void recordEvent(Recorder* recorder, RecordType type, int id);

/**
 * End a step: count it with the one before it, or keep it and drop the oldest ones when there is no room (T4, T5). A step
 * without events is forgotten (T3).
 * @param recorder The recorder.
 */
void endRecordedStep(Recorder* recorder);

/**
 * Copy what is kept, from any thread, or from inside a step, which is then not in the copy (T7). The recorder never waits for
 * it: the oldest steps dropped during the copy are counted as lost.
 * @param recorder The recorder.
 * @return The copy, or NULL without memory.
 */
Recording* copyRecorder(const Recorder* recorder);

/**
 * Free a copy.
 * @param recording The address of the copy pointer, set to NULL.
 */
void freeRecording(Recording** recording);

/**
 * Get the type of an event.
 * @param event The event, from a copy.
 * @return The type.
 */
RecordType getRecordType(uint64_t event);

/**
 * Get the ID that goes with an event.
 * @param event The event, from a copy.
 * @return The ID.
 */
int getRecordId(uint64_t event);

#endif /* RECORDER_H */
