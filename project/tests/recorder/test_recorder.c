/*
 * File: test_recorder.c
 * Created Date: Wednesday, December 23rd 2026, 3:20:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Fri Dec 25 2026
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

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "trace/recorder.h"
#include "unity.h"

#define MAX_STEPS 3000
#define MAX_EVENTS 8
#define THREAD_STEPS 200000

/* A step of the literal version of the rules, which keeps everything. */
typedef struct NaiveStep {
    int m_events[MAX_EVENTS];
    int m_eventCount;
    uint64_t m_time;
} NaiveStep;

static Recorder* recorder = NULL;
static uint64_t now = 0; /* the time of the clock below, in microseconds */
static char text[4096];
static NaiveStep naive[MAX_STEPS];
static unsigned int seed = 1;

/**
 * Put the clock back before each test.
 */
void setUp(void) { now = 1000000; }

/**
 * Free the recorder after each test.
 */
void tearDown(void) { freeRecorder(&recorder); }

/**
 * Give the time that the test chose.
 * @return The time in nanoseconds, never a whole number of microseconds.
 */
static uint64_t readTestClock(void) { return now * 1000 + 999; }

/**
 * Record a step.
 * @param time Its time, since the recorder was created.
 * @param letters Its events: S for a start, E for an end, T0 to T9 for a transition, and S0 to S9 for a state.
 */
static void step(uint64_t time, const char* letters) {
    now = 1000000 + time;
    beginRecordedStep(recorder, strncmp(letters, "start", 5) == 0);

    for (const char* letter = letters; *letter != '\0'; letter++) {
        if (*letter == 'T' || *letter == 'S') {
            recordEvent(recorder, *letter == 'T' ? RECORD_TRANSITION : RECORD_ENTER, letter[1] - '0');
        } else if (*letter == 'E') {
            recordEvent(recorder, RECORD_END, -1);
        }
    }

    endRecordedStep(recorder);
}

/**
 * Describe what is recorded: the number of steps lost, then each step with its time and its events, and what the file says of a
 * repeated one.
 * @return The description.
 */
static const char* describe(void) {
    static const char letters[] = "sTSIEX";
    Recording* recording = copyRecorder(recorder);
    int length = snprintf(text, sizeof(text), "lost %d", (int)recording->m_lostCount);

    for (size_t i = 0; i < recording->m_stepCount; i++) {
        const RecordedStep* recorded = &recording->m_steps[i];
        length += snprintf(text + length, sizeof(text) - (size_t)length, "; %d", (int)recorded->m_time);

        for (size_t j = 0; j < recorded->m_eventCount; j++) {
            uint64_t event = recording->m_events[recorded->m_firstEvent + j];
            length += snprintf(text + length, sizeof(text) - (size_t)length, " %c%d", letters[getRecordType(event)], getRecordId(event));
        }

        if (recorded->m_count > 1) {
            length +=
                snprintf(text + length, sizeof(text) - (size_t)length, " x%d to %d, %d to %d", (int)recorded->m_count, (int)recorded->m_last, (int)recorded->m_shortest, (int)recorded->m_longest);
        }
    }

    freeRecording(&recording);

    return text;
}

/**
 * Equal steps in a row take one entry, with the times of the first and of the last, and the extreme intervals (T5). The time 0 is
 * the creation (T8).
 */
static void testGrouped(void) {
    recorder = createRecorder(100, true, readTestClock);
    TEST_ASSERT_EQUAL_STRING("lost 0", describe());

    step(0, "start T0 S1");
    step(100, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 0; 0 s0 T0 S1; 100 T3 S2", describe());
    step(130, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 0; 0 s0 T0 S1; 100 T3 S2 x2 to 130, 30 to 30", describe());
    step(180, "T3 S2");
    step(190, "T3 S2");
    step(200, "T4 S2");
    step(210, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 0; 0 s0 T0 S1; 100 T3 S2 x4 to 190, 10 to 50; 200 T4 S2; 210 T3 S2", describe());
}

/**
 * Steps are equal only when they have as many events, in the same order, of the same types and with the same IDs.
 */
static void testAlmostEqual(void) {
    recorder = createRecorder(100, true, readTestClock);
    step(1, "T1 S2");
    step(2, "T1 S2 S3");
    step(3, "T1 S2");
    step(4, "S2 T1");
    step(5, "T1 T2");
    step(6, "T1 S1");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 T1 S2; 2 T1 S2 S3; 3 T1 S2; 4 S2 T1; 5 T1 T2; 6 T1 S1", describe());
}

/**
 * Without grouping, every step is recorded with its own time (T11).
 */
static void testNotGrouped(void) {
    recorder = createRecorder(4, false, readTestClock);
    step(1, "T3 S2");
    step(2, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 T3 S2; 2 T3 S2", describe());
    step(3, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 1; 2 T3 S2; 3 T3 S2", describe());
}

/**
 * The mark of a run is an event like the others: runs of one equal step are counted together (T6).
 */
static void testRuns(void) {
    recorder = createRecorder(100, true, readTestClock);
    step(1, "start T0 E");
    step(2, "start T0 E");
    step(3, "T0 E");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 s0 T0 E-1 x2 to 2, 1 to 1; 3 T0 E-1", describe());
}

/**
 * The oldest steps are dropped, never a part of one, and an entry counts for all its steps (T4). A step that joins the last entry
 * drops nothing.
 */
static void testRoom(void) {
    recorder = createRecorder(5, true, readTestClock);
    step(1, "T1 S1");
    step(2, "T1 S1");
    step(3, "T1 S1");
    step(4, "T2 S2 S3");
    step(5, "T2 S2 S3");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 T1 S1 x3 to 3, 1 to 1; 4 T2 S2 S3 x2 to 5, 1 to 1", describe());
    step(6, "E");
    TEST_ASSERT_EQUAL_STRING("lost 3; 4 T2 S2 S3 x2 to 5, 1 to 1; 6 E-1", describe());
    step(7, "T1 S1 S2 S3 S4");
    TEST_ASSERT_EQUAL_STRING("lost 6; 7 T1 S1 S2 S3 S4", describe());
}

/**
 * A step larger than the room is lost with all that precedes it, so there is no hole, and what follows is recorded (T4).
 */
static void testTooLargeStep(void) {
    recorder = createRecorder(3, true, readTestClock);
    step(1, "T1 S1");
    step(2, "T1 S1 S2 S3");
    TEST_ASSERT_EQUAL_STRING("lost 2", describe());
    step(3, "T1 S1 S2 S3");
    TEST_ASSERT_EQUAL_STRING("lost 3", describe());
    step(4, "T1 S1");
    step(5, "T1 S1");
    TEST_ASSERT_EQUAL_STRING("lost 3; 4 T1 S1 x2 to 5, 1 to 1", describe());
}

/**
 * A step without events is not recorded, nor counted anywhere (T3).
 */
static void testNothingReported(void) {
    recorder = createRecorder(1, true, readTestClock);
    step(1, "E");
    step(2, "");
    step(3, "E");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 E-1 x2 to 3, 2 to 2", describe());
}

/**
 * A copy made during a step has all that was complete before it, although the step fills the room and more, and it does not
 * wait for its end (T7).
 */
static void testCopyDuringStep(void) {
    recorder = createRecorder(4, true, readTestClock);
    step(1, "T1 S1");
    step(2, "T2 S2");
    now += 5;
    beginRecordedStep(recorder, true);

    for (int i = 0; i < 20; i++) {
        recordEvent(recorder, RECORD_ENTER, 9);
        TEST_ASSERT_EQUAL_STRING("lost 0; 1 T1 S1; 2 T2 S2", describe());
    }

    endRecordedStep(recorder);
    TEST_ASSERT_EQUAL_STRING("lost 3", describe());
}

/**
 * Emptying forgets the steps, kept and lost, and keeps the origin of the times (T9). The first step after it joins nothing.
 */
static void testEmpty(void) {
    recorder = createRecorder(4, true, readTestClock);
    step(1, "T1 S1");
    step(2, "T2 S2");
    step(3, "T3 S3");
    emptyRecorder(recorder);
    TEST_ASSERT_EQUAL_STRING("lost 0", describe());
    step(4, "T3 S3");
    step(5, "T3 S3");
    TEST_ASSERT_EQUAL_STRING("lost 0; 4 T3 S3 x2 to 5, 1 to 1", describe());
}

/**
 * Give a number that looks random, the same at each run.
 * @param limit The number of values possible.
 * @return A number from 0 to limit - 1.
 */
static int choose(int limit) {
    seed = seed * 1103515245U + 12345U;

    return (int)(seed / 65536U % (unsigned int)limit);
}

/**
 * Check whether two steps of the literal version are equal.
 * @param first A step.
 * @param second Another one.
 * @return Whether they are.
 */
static bool areEqual(const NaiveStep* first, const NaiveStep* second) {
    return first->m_eventCount == second->m_eventCount && memcmp(first->m_events, second->m_events, (size_t)first->m_eventCount * sizeof(int)) == 0;
}

/**
 * Find the first step of the entry that ends with a step.
 * @param last The step.
 * @param isGrouped Whether equal steps are together.
 * @return The number of the first step.
 */
static int findEntryStart(int last, bool isGrouped) {
    while (isGrouped && last > 0 && areEqual(&naive[last - 1], &naive[last])) {
        last--;
    }

    return last;
}

/**
 * Compare a copy with the literal rules, applied from the end to all the steps ever made.
 * @param stepCount The number of steps made.
 * @param size The room.
 * @param isGrouped Whether equal steps are together.
 */
static void compareWithNaive(int stepCount, int size, bool isGrouped) {
    Recording* recording = copyRecorder(recorder);
    int last = stepCount - 1;
    int used = 0;
    size_t left = recording->m_stepCount;

    while (last >= 0 && used + naive[last].m_eventCount <= size) {
        int first = findEntryStart(last, isGrouped);
        uint64_t shortest = last > first ? UINT64_MAX : 0;
        uint64_t longest = 0;

        for (int i = first + 1; i <= last; i++) {
            uint64_t interval = naive[i].m_time - naive[i - 1].m_time;
            shortest = interval < shortest ? interval : shortest;
            longest = interval > longest ? interval : longest;
        }

        TEST_ASSERT_TRUE(left > 0);
        left--;
        const RecordedStep* recorded = &recording->m_steps[left];
        TEST_ASSERT_EQUAL_UINT64(last - first + 1, recorded->m_count);
        TEST_ASSERT_EQUAL_UINT64(naive[first].m_time, recorded->m_time);
        TEST_ASSERT_EQUAL_UINT64(naive[last].m_time, recorded->m_last);
        TEST_ASSERT_EQUAL_UINT64(shortest, recorded->m_shortest);
        TEST_ASSERT_EQUAL_UINT64(longest, recorded->m_longest);
        TEST_ASSERT_EQUAL_size_t(naive[last].m_eventCount, recorded->m_eventCount);

        for (int i = 0; i < naive[last].m_eventCount; i++) {
            TEST_ASSERT_EQUAL_INT(naive[last].m_events[i], getRecordId(recording->m_events[recorded->m_firstEvent + (size_t)i]));
        }

        used += naive[last].m_eventCount;
        last = first - 1;
    }

    TEST_ASSERT_EQUAL_size_t(0, left);
    TEST_ASSERT_EQUAL_UINT64(last + 1, recording->m_lostCount);
    freeRecording(&recording);
}

/**
 * Thousands of steps in rooms of every small size give what the literal rules give, after each step.
 */
static void testLikeTheRules(void) {
    for (int round = 0; round < 60; round++) {
        int size = 1 + round / 2;
        bool isGrouped = round % 2 == 0;
        now = 1000000;
        recorder = createRecorder((size_t)size, isGrouped, readTestClock);

        for (int i = 0; i < 300; i++) {
            now += (uint64_t)choose(50);
            naive[i].m_time = now - 1000000;
            naive[i].m_eventCount = 1 + choose(choose(4) == 0 ? MAX_EVENTS : 2);
            beginRecordedStep(recorder, false);

            for (int j = 0; j < naive[i].m_eventCount; j++) {
                naive[i].m_events[j] = choose(8) == 0;
                recordEvent(recorder, RECORD_ENTER, naive[i].m_events[j]);
            }

            endRecordedStep(recorder);
            compareWithNaive(i + 1, size, isGrouped);
        }

        freeRecorder(&recorder);
    }
}

/**
 * Give the time as the number of times it was asked, which only one thread does.
 * @return The time in nanoseconds: 0 first, then one microsecond more each time.
 */
static uint64_t countCalls(void) {
    now++;

    return now * 1000;
}

/**
 * Work out what the steps of the thread below do: each does the same as its neighbours, up to nine times in a row.
 * @param number The number of the step.
 * @return A number that two steps share when they are equal.
 */
static int getKind(uint64_t number) { return (int)(number / 16 * 8 + (number % 16 < 9 ? 0 : number % 16 - 8)); }

/* What the thread that makes steps shares with the one that copies them. */
typedef struct Stepping {
    atomic_int m_copyCount;
    atomic_int m_isOver;
    uint64_t m_stepCount; /* to read once the thread is over */
} Stepping;

/**
 * Make steps as fast as possible, and go on until a copy was made meanwhile. The number of the step gives its events, and its time as the
 * clock moves once for each step.
 * @param argument A Stepping, completed at the end.
 * @return NULL.
 */
static void* makeSteps(void* argument) {
    Stepping* stepping = (Stepping*)argument;
    uint64_t i = 0;

    for (; i < THREAD_STEPS || atomic_load(&stepping->m_copyCount) == 0; i++) {
        int kind = getKind(i);
        beginRecordedStep(recorder, false);

        for (int j = 0; j <= kind % 5; j++) {
            recordEvent(recorder, RECORD_ENTER, kind + j);
        }

        endRecordedStep(recorder);
    }

    stepping->m_stepCount = i;
    atomic_store(&stepping->m_isOver, 1);

    return NULL;
}

/**
 * Check a copy made while the thread makes steps: every number must be the one that the step really had.
 * @param recording The copy.
 * @param size The room.
 * @return The number of steps ever made when it was copied, or -1 when something is wrong.
 */
static int64_t checkCopy(const Recording* recording, size_t size) {
    uint64_t number = recording->m_lostCount;
    size_t used = 0;
    bool isRight = true;

    for (size_t i = 0; i < recording->m_stepCount; i++) {
        const RecordedStep* recorded = &recording->m_steps[i];
        int kind = getKind(number);
        isRight = isRight && recorded->m_time == number + 1 && recorded->m_last == number + recorded->m_count;
        isRight = isRight && recorded->m_shortest == (recorded->m_count > 1) && recorded->m_longest == recorded->m_shortest;
        isRight = isRight && recorded->m_count >= 1 && getKind(number + recorded->m_count - 1) == kind;
        isRight = isRight && recorded->m_eventCount == (size_t)(kind % 5) + 1;

        for (size_t j = 0; j < recorded->m_eventCount && isRight; j++) {
            isRight = getRecordId(recording->m_events[recorded->m_firstEvent + j]) == kind + (int)j;
        }

        used += recorded->m_eventCount;
        number += recorded->m_count;
    }

    return isRight && used <= size ? (int64_t)number : -1;
}

/**
 * Copies made while another thread makes steps, with nothing that synchronizes them, are never torn, whatever the room (T7).
 * ThreadSanitizer tells what is shared without care.
 */
static void testCopyFromAnotherThread(void) {
    const size_t sizes[] = {1, 2, 5, 12, 100, 5000};

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        pthread_t thread;
        Stepping stepping = {0, 0, 0};
        int64_t before = 0;
        now = 0;
        recorder = createRecorder(sizes[i], true, countCalls);
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, makeSteps, &stepping));

        while (atomic_load(&stepping.m_isOver) == 0 && before >= 0) {
            Recording* recording = copyRecorder(recorder);
            int64_t number = checkCopy(recording, sizes[i]);
            before = number >= before ? number : -1;
            atomic_fetch_add(&stepping.m_copyCount, 1);
            freeRecording(&recording);
        }

        pthread_join(thread, NULL);
        TEST_ASSERT_TRUE_MESSAGE(before >= 0, "a copy is torn, or older than the one before it");
        TEST_ASSERT_TRUE(atomic_load(&stepping.m_copyCount) > 0);

        Recording* recording = copyRecorder(recorder);
        TEST_ASSERT_EQUAL_INT64(stepping.m_stepCount, checkCopy(recording, sizes[i]));
        freeRecording(&recording);
        freeRecorder(&recorder);
    }
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testGrouped);
    RUN_TEST(testAlmostEqual);
    RUN_TEST(testNotGrouped);
    RUN_TEST(testRuns);
    RUN_TEST(testRoom);
    RUN_TEST(testTooLargeStep);
    RUN_TEST(testNothingReported);
    RUN_TEST(testCopyDuringStep);
    RUN_TEST(testEmpty);
    RUN_TEST(testLikeTheRules);
    RUN_TEST(testCopyFromAnotherThread);

    return UNITY_END();
}
