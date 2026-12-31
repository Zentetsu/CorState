/*
 * File: test_recorder.c
 * Created Date: Wednesday, December 23rd 2026, 3:20:00 pm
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
typedef struct {
    int events[MAX_EVENTS];
    int event_count;
    uint64_t time;
} naive_step_t;

static cs_recorder_t* recorder = NULL;
static uint64_t now = 0; /* the time of the clock below, in microseconds */
static char text[4096];
static naive_step_t naive[MAX_STEPS];
static unsigned int seed = 1;

/**
 * Put the clock back before each test.
 */
void setUp(void) { now = 1000000; }

/**
 * Free the recorder after each test.
 */
void tearDown(void) { cs_recorder_free(&recorder); }

/**
 * Give the time that the test chose.
 * @return The time in nanoseconds, never a whole number of microseconds.
 */
static uint64_t read_test_clock(void) { return now * 1000 + 999; }

/**
 * Record a step.
 * @param time Its time, since the recorder was created.
 * @param letters Its events: S for a start, E for an end, T0 to T9 for a transition, and S0 to S9 for a state.
 */
static void step(uint64_t time, const char* letters) {
    now = 1000000 + time;
    cs_recorder_begin_recorded_step(recorder, strncmp(letters, "start", 5) == 0);

    for (const char* letter = letters; *letter != '\0'; letter++) {
        if (*letter == 'T' || *letter == 'S') {
            cs_recorder_record_event(recorder, *letter == 'T' ? RECORD_TRANSITION : RECORD_ENTER, letter[1] - '0');
        } else if (*letter == 'E') {
            cs_recorder_record_event(recorder, RECORD_END, -1);
        }
    }

    cs_recorder_end_recorded_step(recorder);
}

/**
 * Describe what is recorded: the number of steps lost, then each step with its time and its events, and what the file says of a
 * repeated one.
 * @return The description.
 */
static const char* describe(void) {
    static const char letters[] = "sTSIEX";
    cs_recording_t* recording = cs_recorder_copy(recorder);
    int length = snprintf(text, sizeof(text), "lost %d", (int)recording->lost_count);

    for (size_t i = 0; i < recording->step_count; i++) {
        const cs_recorded_step_t* recorded = &recording->steps[i];
        length += snprintf(text + length, sizeof(text) - (size_t)length, "; %d", (int)recorded->time);

        for (size_t j = 0; j < recorded->event_count; j++) {
            uint64_t event = recording->events[recorded->first_event + j];
            length += snprintf(text + length, sizeof(text) - (size_t)length, " %c%d", letters[cs_recorder_get_record_type(event)], cs_recorder_get_record_id(event));
        }

        if (recorded->count > 1) {
            length += snprintf(text + length, sizeof(text) - (size_t)length, " x%d to %d, %d to %d", (int)recorded->count, (int)recorded->last, (int)recorded->shortest, (int)recorded->longest);
        }
    }

    cs_recorder_free_recording(&recording);

    return text;
}

/**
 * Equal steps in a row take one entry, with the times of the first and of the last, and the extreme intervals (T5). The time 0 is
 * the creation (T8).
 */
static void test_grouped(void) {
    recorder = cs_recorder_create(100, true, read_test_clock);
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
static void test_almost_equal(void) {
    recorder = cs_recorder_create(100, true, read_test_clock);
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
static void test_not_grouped(void) {
    recorder = cs_recorder_create(4, false, read_test_clock);
    step(1, "T3 S2");
    step(2, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 T3 S2; 2 T3 S2", describe());
    step(3, "T3 S2");
    TEST_ASSERT_EQUAL_STRING("lost 1; 2 T3 S2; 3 T3 S2", describe());
}

/**
 * The mark of a run is an event like the others: runs of one equal step are counted together (T6).
 */
static void test_runs(void) {
    recorder = cs_recorder_create(100, true, read_test_clock);
    step(1, "start T0 E");
    step(2, "start T0 E");
    step(3, "T0 E");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 s0 T0 E-1 x2 to 2, 1 to 1; 3 T0 E-1", describe());
}

/**
 * The oldest steps are dropped, never a part of one, and an entry counts for all its steps (T4). A step that joins the last entry
 * drops nothing.
 */
static void test_room(void) {
    recorder = cs_recorder_create(5, true, read_test_clock);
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
static void test_too_large_step(void) {
    recorder = cs_recorder_create(3, true, read_test_clock);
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
static void test_nothing_reported(void) {
    recorder = cs_recorder_create(1, true, read_test_clock);
    step(1, "E");
    step(2, "");
    step(3, "E");
    TEST_ASSERT_EQUAL_STRING("lost 0; 1 E-1 x2 to 3, 2 to 2", describe());
}

/**
 * A copy made during a step has all that was complete before it, although the step fills the room and more, and it does not
 * wait for its end (T7).
 */
static void test_copy_during_step(void) {
    recorder = cs_recorder_create(4, true, read_test_clock);
    step(1, "T1 S1");
    step(2, "T2 S2");
    now += 5;
    cs_recorder_begin_recorded_step(recorder, true);

    for (int i = 0; i < 20; i++) {
        cs_recorder_record_event(recorder, RECORD_ENTER, 9);
        TEST_ASSERT_EQUAL_STRING("lost 0; 1 T1 S1; 2 T2 S2", describe());
    }

    cs_recorder_end_recorded_step(recorder);
    TEST_ASSERT_EQUAL_STRING("lost 3", describe());
}

/**
 * Emptying forgets the steps, kept and lost, and keeps the origin of the times (T9). The first step after it joins nothing.
 */
static void test_empty(void) {
    recorder = cs_recorder_create(4, true, read_test_clock);
    step(1, "T1 S1");
    step(2, "T2 S2");
    step(3, "T3 S3");
    cs_recorder_empty(recorder);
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
static bool are_equal(const naive_step_t* first, const naive_step_t* second) {
    return first->event_count == second->event_count && memcmp(first->events, second->events, (size_t)first->event_count * sizeof(int)) == 0;
}

/**
 * Find the first step of the entry that ends with a step.
 * @param last The step.
 * @param is_grouped Whether equal steps are together.
 * @return The number of the first step.
 */
static int find_entry_start(int last, bool is_grouped) {
    while (is_grouped && last > 0 && are_equal(&naive[last - 1], &naive[last])) {
        last--;
    }

    return last;
}

/**
 * Compare a copy with the literal rules, applied from the end to all the steps ever made.
 * @param step_count The number of steps made.
 * @param size The room.
 * @param is_grouped Whether equal steps are together.
 */
static void compare_with_naive(int step_count, int size, bool is_grouped) {
    cs_recording_t* recording = cs_recorder_copy(recorder);
    int last = step_count - 1;
    int used = 0;
    size_t left = recording->step_count;

    while (last >= 0 && used + naive[last].event_count <= size) {
        int first = find_entry_start(last, is_grouped);
        uint64_t shortest = last > first ? UINT64_MAX : 0;
        uint64_t longest = 0;

        for (int i = first + 1; i <= last; i++) {
            uint64_t interval = naive[i].time - naive[i - 1].time;
            shortest = interval < shortest ? interval : shortest;
            longest = interval > longest ? interval : longest;
        }

        TEST_ASSERT_TRUE(left > 0);
        left--;
        const cs_recorded_step_t* recorded = &recording->steps[left];
        TEST_ASSERT_EQUAL_UINT64(last - first + 1, recorded->count);
        TEST_ASSERT_EQUAL_UINT64(naive[first].time, recorded->time);
        TEST_ASSERT_EQUAL_UINT64(naive[last].time, recorded->last);
        TEST_ASSERT_EQUAL_UINT64(shortest, recorded->shortest);
        TEST_ASSERT_EQUAL_UINT64(longest, recorded->longest);
        TEST_ASSERT_EQUAL_size_t(naive[last].event_count, recorded->event_count);

        for (int i = 0; i < naive[last].event_count; i++) {
            TEST_ASSERT_EQUAL_INT(naive[last].events[i], cs_recorder_get_record_id(recording->events[recorded->first_event + (size_t)i]));
        }

        used += naive[last].event_count;
        last = first - 1;
    }

    TEST_ASSERT_EQUAL_size_t(0, left);
    TEST_ASSERT_EQUAL_UINT64(last + 1, recording->lost_count);
    cs_recorder_free_recording(&recording);
}

/**
 * Thousands of steps in rooms of every small size give what the literal rules give, after each step.
 */
static void test_like_the_rules(void) {
    for (int round = 0; round < 60; round++) {
        int size = 1 + round / 2;
        bool is_grouped = round % 2 == 0;
        now = 1000000;
        recorder = cs_recorder_create((size_t)size, is_grouped, read_test_clock);

        for (int i = 0; i < 300; i++) {
            now += (uint64_t)choose(50);
            naive[i].time = now - 1000000;
            naive[i].event_count = 1 + choose(choose(4) == 0 ? MAX_EVENTS : 2);
            cs_recorder_begin_recorded_step(recorder, false);

            for (int j = 0; j < naive[i].event_count; j++) {
                naive[i].events[j] = choose(8) == 0;
                cs_recorder_record_event(recorder, RECORD_ENTER, naive[i].events[j]);
            }

            cs_recorder_end_recorded_step(recorder);
            compare_with_naive(i + 1, size, is_grouped);
        }

        cs_recorder_free(&recorder);
    }
}

/**
 * Give the time as the number of times it was asked, which only one thread does.
 * @return The time in nanoseconds: 0 first, then one microsecond more each time.
 */
static uint64_t count_calls(void) {
    now++;

    return now * 1000;
}

/**
 * Work out what the steps of the thread below do: each does the same as its neighbours, up to nine times in a row.
 * @param number The number of the step.
 * @return A number that two steps share when they are equal.
 */
static int get_kind(uint64_t number) { return (int)(number / 16 * 8 + (number % 16 < 9 ? 0 : number % 16 - 8)); }

/* What the thread that makes steps shares with the one that copies them. */
typedef struct {
    atomic_int copy_count;
    atomic_int is_over;
    uint64_t step_count; /* to read once the thread is over */
} stepping_t;

/**
 * Make steps as fast as possible, and go on until a copy was made meanwhile. The number of the step gives its events, and its time as the
 * clock moves once for each step.
 * @param argument A Stepping, completed at the end.
 * @return NULL.
 */
static void* make_steps(void* argument) {
    stepping_t* stepping = (stepping_t*)argument;
    uint64_t i = 0;

    for (; i < THREAD_STEPS || atomic_load(&stepping->copy_count) == 0; i++) {
        int kind = get_kind(i);
        cs_recorder_begin_recorded_step(recorder, false);

        for (int j = 0; j <= kind % 5; j++) {
            cs_recorder_record_event(recorder, RECORD_ENTER, kind + j);
        }

        cs_recorder_end_recorded_step(recorder);
    }

    stepping->step_count = i;
    atomic_store(&stepping->is_over, 1);

    return NULL;
}

/**
 * Check a copy made while the thread makes steps: every number must be the one that the step really had.
 * @param recording The copy.
 * @param size The room.
 * @return The number of steps ever made when it was copied, or -1 when something is wrong.
 */
static int64_t check_copy(const cs_recording_t* recording, size_t size) {
    uint64_t number = recording->lost_count;
    size_t used = 0;
    bool is_right = true;

    for (size_t i = 0; i < recording->step_count; i++) {
        const cs_recorded_step_t* recorded = &recording->steps[i];
        int kind = get_kind(number);
        is_right = is_right && recorded->time == number + 1 && recorded->last == number + recorded->count;
        is_right = is_right && recorded->shortest == (recorded->count > 1) && recorded->longest == recorded->shortest;
        is_right = is_right && recorded->count >= 1 && get_kind(number + recorded->count - 1) == kind;
        is_right = is_right && recorded->event_count == (size_t)(kind % 5) + 1;

        for (size_t j = 0; j < recorded->event_count && is_right; j++) {
            is_right = cs_recorder_get_record_id(recording->events[recorded->first_event + j]) == kind + (int)j;
        }

        used += recorded->event_count;
        number += recorded->count;
    }

    return is_right && used <= size ? (int64_t)number : -1;
}

/**
 * Copies made while another thread makes steps, with nothing that synchronizes them, are never torn, whatever the room (T7).
 * ThreadSanitizer tells what is shared without care.
 */
static void test_copy_from_another_thread(void) {
    const size_t sizes[] = {1, 2, 5, 12, 100, 5000};

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        pthread_t thread;
        stepping_t stepping = {0, 0, 0};
        int64_t before = 0;
        now = 0;
        recorder = cs_recorder_create(sizes[i], true, count_calls);
        TEST_ASSERT_EQUAL_INT(0, pthread_create(&thread, NULL, make_steps, &stepping));

        while (atomic_load(&stepping.is_over) == 0 && before >= 0) {
            cs_recording_t* recording = cs_recorder_copy(recorder);
            int64_t number = check_copy(recording, sizes[i]);
            before = number >= before ? number : -1;
            atomic_fetch_add(&stepping.copy_count, 1);
            cs_recorder_free_recording(&recording);
        }

        pthread_join(thread, NULL);
        TEST_ASSERT_TRUE_MESSAGE(before >= 0, "a copy is torn, or older than the one before it");
        TEST_ASSERT_TRUE(atomic_load(&stepping.copy_count) > 0);

        cs_recording_t* recording = cs_recorder_copy(recorder);
        TEST_ASSERT_EQUAL_INT64(stepping.step_count, check_copy(recording, sizes[i]));
        cs_recorder_free_recording(&recording);
        cs_recorder_free(&recorder);
    }
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_grouped);
    RUN_TEST(test_almost_equal);
    RUN_TEST(test_not_grouped);
    RUN_TEST(test_runs);
    RUN_TEST(test_room);
    RUN_TEST(test_too_large_step);
    RUN_TEST(test_nothing_reported);
    RUN_TEST(test_copy_during_step);
    RUN_TEST(test_empty);
    RUN_TEST(test_like_the_rules);
    RUN_TEST(test_copy_from_another_thread);

    return UNITY_END();
}
