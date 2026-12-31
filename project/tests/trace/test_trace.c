/*
 * File: test_trace.c
 * Created Date: Wednesday, December 23rd 2026, 4:05:00 pm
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

/* For symlink, setrlimit and nanosleep. */
#define _XOPEN_SOURCE 700

#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "corstate/corstate.h"
#include "support/support.h"
#include "unity.h"

#define FOLDER CS_TEST_OUTPUT_DIR "/trace"
#define TRACE_PATH FOLDER "/robot.trace.jsonl"
#define SAVE_COUNT 300
#define PATIENCE 1000 /* the steps made during one save, before the machine waits for its end */
#define ROBOT_LINE                                                                                                    \
    "{\"corstate_trace\": 1, \"date\": \"*\", \"lost\": 0, \"states\": [{\"id\": 1}, {\"id\": 2}], \"transitions\": " \
    "[{\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1}, {\"id\": 1, \"id_in\": 1, \"id_out\": 2}, {\"id\": 2, \"id_in\": 2, \"id_out\": \"inf\"}]}\n"

/* What a thread saves, and what it found. */
typedef struct {
    const cs_state_machine_t* machine;
    const char* path;
    int error_count;
    atomic_int is_over;
    atomic_int change_count; /* of the starts and the ends of its saves: odd during a save */
} saver_t;

/* What the thread that steps the machine saw of a saver. */
typedef struct {
    int change_count;
    int step_count; /* the steps made since it changed */
} watch_t;

static cs_state_machine_t* sm = NULL;
static int is_open = 1;
static int event_count = 0;
static cs_err_t nested_error = CS_ERR_OK;

/**
 * Create the machine and the folder of the traces, with no trace in it, before each test.
 */
void setUp(void) {
    mkdir(FOLDER, 0755);
    remove(TRACE_PATH);
    sm = cs_create_state_machine("trace");
    is_open = 1;
    event_count = 0;
    nested_error = CS_ERR_OK;
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * An action that does nothing.
 */
static void rest(void) {}

/**
 * An evaluation that is always true.
 * @return 1.
 */
static int always(void) { return 1; }

/**
 * An evaluation that the test controls.
 * @return Whether the way is open.
 */
static int check_open(void) { return is_open; }

/**
 * An action that waits for a while.
 */
static void wait_little(void) {
    const struct timespec delay = {0, 3000000};
    nanosleep(&delay, NULL);
}

/**
 * An action that saves the trace of its own machine.
 */
static void save_inside(void) { nested_error = cs_save_trace(sm, TRACE_PATH); }

/**
 * Build the machine 1 -> 2 -> end.
 * @param action The action of the state 2.
 */
static void build_robot(void (*action)(void)) {
    cs_support_add_state(sm, 2, CS_NO_ID, false, action);
    cs_support_add_state(sm, 1, CS_NO_ID, false, rest);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 1, 1, 2, check_open);
    cs_support_add_transition(sm, 2, 2, CS_FINAL, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
}

/**
 * Put a mark in the place of a date or of a time.
 * @param text The text, changed.
 * @param key What comes before each of them.
 */
static void hide_after(char* text, const char* key) {
    for (char* found = strstr(text, key); found != NULL; found = strstr(found + 1, key)) {
        char* start = found + strlen(key);
        size_t length = strspn(start, "0123456789-:TZ");
        memmove(start + 1, start + length, strlen(start + length) + 1);
        *start = '*';
    }
}

/**
 * Read a file.
 * @param path The path.
 * @return The content, valid until the next call, or an empty text.
 */
static char* read_whole(const char* path) {
    static char text[65536];
    FILE* file = fopen(path, "rb");
    size_t size = file != NULL ? fread(text, 1, sizeof(text) - 1, file) : 0;
    text[size] = '\0';

    if (file != NULL) {
        fclose(file);
    }

    return text;
}

/**
 * Save the trace, and read the file with marks in the place of the date and of the times.
 * @return The content, valid until the next call.
 */
static const char* save(void) {
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_save_trace(sm, TRACE_PATH));
    char* text = read_whole(TRACE_PATH);
    hide_after(text, "\"date\": \"");
    hide_after(text, "\"t\": ");
    hide_after(text, "\"last\": ");
    hide_after(text, "\"shortest\": ");
    hide_after(text, "\"longest\": ");

    return text;
}

/**
 * The bytes of the file, for a machine built by hand whose parents are worked out by the check: states by ID, transitions in their
 * order, "inf", negative IDs and interrupts as in a machine file, each kind of event, and a step that repeats itself.
 */
static void test_bytes(void) {
    cs_support_add_state(sm, 30, CS_NO_ID, true, rest);
    cs_support_add_state(sm, 4, CS_NO_ID, false, rest);
    cs_support_add_state(sm, 1, CS_NO_ID, false, rest);
    cs_support_add_transition(sm, 7, CS_INITIAL, 1, always);
    cs_support_add_transition(sm, 0, 1, 30, check_open);
    cs_support_add_transition(sm, 3, 1, 1, always);
    cs_support_add_transition(sm, 5, -30, 4, always);
    cs_support_add_transition(sm, 6, 4, -30, always);
    cs_set_tr_interrupt(cs_support_add_transition(sm, 8, 30, 1, check_open), true);
    cs_support_add_transition(sm, 9, 30, CS_FINAL, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));

    is_open = 0;
    for (int i = 0; i < 5; i++) {
        is_open = i == 4;
        cs_step(sm);
    }
    is_open = 0;
    while (cs_step(sm) == CS_STATUS_RUNNING) {
    }

    TEST_ASSERT_EQUAL_STRING(
        "{\"corstate_trace\": 1, \"date\": \"*\", \"lost\": 0, \"states\": [{\"id\": 1}, {\"id\": 4, \"parent\": 30}, {\"id\": 30}], \"transitions\": ["
        "{\"id\": 7, \"id_in\": \"inf\", \"id_out\": 1}, {\"id\": 0, \"id_in\": 1, \"id_out\": 30}, {\"id\": 3, \"id_in\": 1, \"id_out\": 1}, "
        "{\"id\": 5, \"id_in\": -30, \"id_out\": 4}, {\"id\": 6, \"id_in\": 4, \"id_out\": -30}, {\"id\": 8, \"id_in\": 30, \"id_out\": 1, \"interrupt\": true}, "
        "{\"id\": 9, \"id_in\": 30, \"id_out\": \"inf\"}]}\n"
        "{\"t\": *, \"events\": [{\"start\": true}, {\"transition\": 7}, {\"enter\": 1}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 3}, {\"enter\": 1}], \"count\": 3, \"last\": *, \"shortest\": *, \"longest\": *}\n"
        "{\"t\": *, \"events\": [{\"transition\": 0}, {\"enter\": 30}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 5}, {\"enter\": 4}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 6}, {\"inner\": 30}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 9}, {\"end\": true}]}\n",
        save());
}

/**
 * The message of a blocked state is the one that cs_get_error gave, with what JSON asks to escape. A byte that is not UTF-8 is
 * replaced, or the file would not be JSON.
 */
static void test_blocked_message(void) {
    build_robot(rest);
    cs_state_t* state = cs_create_state(3);
    cs_set_st_name(state, "a\"b\\c/\b\f\n\r\t\x01\x1f\x7f \xC3\xA9\xF0\x9F\x98\x80 \xFF");
    cs_set_st_action(state, rest);
    cs_add_state(sm, state);
    cs_remove_transition(sm, 1);
    cs_support_add_transition(sm, 1, 1, 3, always);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("state 3 (a\"b\\c/\b\f\n\r\t\x01\x1f\x7f \xC3\xA9\xF0\x9F\x98\x80 \xFF) is blocked: none of its transitions is possible", cs_get_error(sm)->message);

    const char* text = strstr(save(), "[{\"error\"");
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_EQUAL_STRING(
        "[{\"error\": 3, \"code\": \"BLOCKED\", \"message\": \"state 3 (a\\\"b\\\\c/\\b\\f\\n\\r\\t\\u0001\\u001f\x7f \xC3\xA9\xF0\x9F\x98\x80 \xEF\xBF\xBD) is blocked: "
        "none of its transitions is possible\"}]}\n",
        text);
}

/**
 * The messages without a name, and without a state, are also those of cs_get_error.
 */
static void test_other_messages(void) {
    char expected[256];

    build_robot(rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    is_open = 0;
    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    snprintf(expected, sizeof(expected), "{\"error\": 1, \"code\": \"BLOCKED\", \"message\": \"%s\"}", cs_get_error(sm)->message);
    TEST_ASSERT_NOT_NULL(strstr(expected, "state 1 (unnamed)"));
    TEST_ASSERT_NOT_NULL(strstr(save(), expected));

    cs_remove_transition(sm, 0);
    cs_support_add_transition(sm, 0, CS_INITIAL, 1, check_open);
    cs_check_state_machine_integrity(sm, true);
    cs_start(sm);
    cs_start(sm);
    snprintf(expected, sizeof(expected), "\"events\": [{\"start\": true}, {\"error\": null, \"code\": \"BLOCKED\", \"message\": \"%s\"}], \"count\": 2, ", cs_get_error(sm)->message);
    TEST_ASSERT_NOT_NULL(strstr(expected, "cannot start"));
    TEST_ASSERT_NOT_NULL(strstr(save(), expected));
}

/**
 * Count the reports.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void count_event(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) { event_count++; }

/**
 * The trace and the report handler do not know each other: each gets everything, whichever is there (T3). Nothing is recorded
 * after the end.
 */
static void test_handler_apart(void) {
    const char* expected = ROBOT_LINE
        "{\"t\": *, \"events\": [{\"start\": true}, {\"transition\": 0}, {\"enter\": 1}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 1}, {\"enter\": 2}]}\n"
        "{\"t\": *, \"events\": [{\"transition\": 2}, {\"end\": true}]}\n";

    build_robot(rest);

    for (int i = 0; i < 2; i++) {
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
        TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
        TEST_ASSERT_EQUAL_STRING(expected, save());
        TEST_ASSERT_EQUAL_INT(i == 0 ? 0 : 6, event_count);
        cs_set_report_handler(sm, count_event, NULL);
    }

    cs_stop_trace(sm);
    cs_start(sm);
    TEST_ASSERT_EQUAL_INT(12, event_count);
}

/**
 * Count the marks of a run in a trace.
 * @param text The trace.
 * @return The number of marks.
 */
static int count_starts(const char* text) {
    int count = 0;

    for (const char* found = strstr(text, "{\"start\": true}"); found != NULL; found = strstr(found + 1, "{\"start\": true}")) {
        count++;
    }

    return count;
}

/**
 * Each run has its mark, whatever ended the one before it, and only when it makes a step (T6). A trace turned on during a run has none
 * before the next one.
 */
static void test_starts(void) {
    build_robot(rest);
    cs_step(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, false));
    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(0, count_starts(save()));

    cs_restart(sm);
    cs_restart(sm);
    TEST_ASSERT_EQUAL_INT(0, count_starts(save()));
    cs_step(sm);
    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(1, count_starts(save()));
    cs_start(sm);
    TEST_ASSERT_EQUAL_INT(2, count_starts(save()));

    cs_stop(sm);
    cs_start(sm);
    const char* end = strstr(save(), "{\"t\": *, \"events\": [{\"start\": true}, {\"end\": true}]}\n");
    TEST_ASSERT_NOT_NULL(end);
    TEST_ASSERT_EQUAL_INT(1, count_starts(end));

    cs_start(sm);
    cs_check_state_machine_integrity(sm, true);
    cs_step(sm);
    TEST_ASSERT_EQUAL_INT(5, count_starts(save()));
}

/**
 * The first line says when the trace is not grouped (T11), and how many steps were lost (T4).
 */
static void test_first_line(void) {
    build_robot(rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 4, false));
    cs_start(sm);
    TEST_ASSERT_NOT_NULL(strstr(save(), "{\"corstate_trace\": 1, \"date\": \"*\", \"lost\": 1, \"grouped\": false, \"states\": [{\"id\": 1}, "));
}

/**
 * Any change of the machine empties the trace at once, and leaves it on (T9). Until the machine is checked again, the file describes
 * none. A call that changes nothing, or a check, empties nothing.
 */
static void test_changes(void) {
    const char* const empty = "{\"corstate_trace\": 1, \"date\": \"*\", \"lost\": 0, \"states\": [], \"transitions\": []}\n";

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 3, true));
    TEST_ASSERT_EQUAL_STRING(empty, save());

    for (int i = 0; i < 4; i++) {
        if (i == 0) {
            build_robot(rest);
        }
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
        cs_start(sm);
        cs_remove_state(sm, 77);
        cs_remove_transition(sm, 77);
        cs_add_state(sm, NULL);
        cs_load_json_file(sm, CS_TEST_DATA_DIR "/robot.json", false);
        cs_check_state_machine_integrity(sm, false);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(save(), "\"lost\": 2, \"states\": [{\"id\": 1}"), "nothing changed");

        if (i == 0) {
            cs_support_add_state(sm, 5, CS_NO_ID, false, rest);
        } else if (i == 1) {
            cs_support_add_transition(sm, 5, 1, 5, always);
        } else if (i == 2) {
            cs_remove_transition(sm, 5);
        } else {
            cs_remove_state(sm, 5);
        }
        TEST_ASSERT_EQUAL_STRING(empty, save());
    }

    cs_check_state_machine_integrity(sm, false);
    TEST_ASSERT_EQUAL_STRING(ROBOT_LINE, save());
}

/**
 * A check that refuses the machine does not hide what it did before, as nothing changed.
 */
static void test_refused_later(void) {
    build_robot(rest);
    cs_remove_transition(sm, 2);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_check_state_machine_integrity(sm, false));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 10, true));
    cs_start(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FINAL_TRANSITION, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_NOT_NULL(strstr(save(), "\"states\": [{\"id\": 1}, {\"id\": 2}], \"transitions\": [{\"id\": 0, "));
    TEST_ASSERT_NOT_NULL(strstr(save(), "{\"error\": 2, "));
}

/**
 * Without a trace, a save is an error that changes nothing (T1), as when it is turned off or was never on. A wrong size leaves the
 * trace as it was.
 */
static void test_errors(void) {
    build_robot(rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_TRACE, cs_save_trace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_ARGUMENT, cs_start_trace(sm, 0, true));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_ARGUMENT, cs_start_trace(sm, -1, true));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_TRACE, cs_save_trace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    cs_start(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_INVALID_ARGUMENT, cs_start_trace(sm, 0, true));
    TEST_ASSERT_EQUAL_INT(1, count_starts(save()));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    TEST_ASSERT_EQUAL_STRING(ROBOT_LINE, save());
    cs_stop_trace(sm);
    cs_stop_trace(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_TRACE, cs_save_trace(sm, TRACE_PATH));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_get_error(sm)->code);
}

/**
 * Count the files of the folder of the traces.
 * @return Their number, or -1.
 */
static int count_files(void) {
    FILE* list = popen("ls -A '" FOLDER "' | wc -l", "r");
    int count = -1;

    if (list != NULL) {
        count = fscanf(list, "%d", &count) == 1 ? count : -1;
        pclose(list);
    }

    return count;
}

/**
 * When the file cannot be written, the one that was there does not change, no other file is left, and the error of the machine is not
 * touched (T7). The disk is full here as soon as a file has ten bytes.
 */
static void test_cannot_write(void) {
    const struct rlimit full = {10, RLIM_INFINITY};
    struct rlimit before;

    build_robot(rest);
    is_open = 0;
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    cs_start(sm);
    save();
    int count = count_files();

    signal(SIGXFSZ, SIG_IGN);
    getrlimit(RLIMIT_FSIZE, &before);
    cs_restart(sm);
    cs_step(sm);
    setrlimit(RLIMIT_FSIZE, &full);
    cs_err_t full_error = cs_save_trace(sm, TRACE_PATH);
    setrlimit(RLIMIT_FSIZE, &before);

    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_WRITTEN, full_error);
    TEST_ASSERT_EQUAL_INT(1, count_starts(read_whole(TRACE_PATH)));
    TEST_ASSERT_EQUAL_INT(count, count_files());
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_WRITTEN, cs_save_trace(sm, FOLDER "/none/robot.trace.jsonl"));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_WRITTEN, cs_save_trace(sm, FOLDER));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_FILE_NOT_WRITTEN, cs_save_trace(sm, ""));
    TEST_ASSERT_EQUAL_INT(count, count_files());
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_get_error(sm)->code);
    TEST_ASSERT_EQUAL_INT(2, count_starts(save()));
}

/**
 * The temporary file takes the name of no other one, and a link stays a link: its file is replaced.
 */
static void test_other_files(void) {
    const char* const names[] = {TRACE_PATH ".0.tmp", TRACE_PATH ".1.tmp"};
    struct stat status;

    build_robot(rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));

    for (int i = 0; i < 2; i++) {
        FILE* file = fopen(names[i], "w");
        TEST_ASSERT_NOT_NULL(file);
        fputs("mine", file);
        fclose(file);
    }

    save();
    remove(FOLDER "/link");
    TEST_ASSERT_EQUAL_INT(0, symlink(TRACE_PATH, FOLDER "/link"));
    cs_start(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_save_trace(sm, FOLDER "/link"));
    TEST_ASSERT_EQUAL_INT(0, lstat(FOLDER "/link", &status));
    TEST_ASSERT_TRUE(S_ISLNK(status.st_mode));
    TEST_ASSERT_EQUAL_INT(1, count_starts(read_whole(TRACE_PATH)));

    for (int i = 0; i < 2; i++) {
        TEST_ASSERT_EQUAL_STRING("mine", read_whole(names[i]));
        remove(names[i]);
    }
    remove(FOLDER "/link");
}

/**
 * Save the trace while the end is reported.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void save_at_end(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) {
    if (event->type == CS_EVENT_END) {
        nested_error = cs_save_trace(machine, TRACE_PATH);
    }
}

/**
 * A save made inside a step has the steps before it, not the one that is running (T7).
 */
static void test_save_inside(void) {
    build_robot(save_inside);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    cs_step(sm);
    cs_step(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, nested_error);
    char* text = read_whole(TRACE_PATH);
    TEST_ASSERT_NOT_NULL(strstr(text, "{\"transition\": 0}, {\"enter\": 1}]}\n"));
    TEST_ASSERT_NULL(strstr(text, "{\"transition\": 1}"));

    cs_set_report_handler(sm, save_at_end, NULL);
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_step(sm));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, nested_error);
    text = read_whole(TRACE_PATH);
    TEST_ASSERT_NOT_NULL(strstr(text, "{\"transition\": 1}, {\"enter\": 2}]}\n"));
    TEST_ASSERT_NULL(strstr(text, "{\"end\": true}"));
    TEST_ASSERT_NOT_NULL(strstr(save(), "{\"end\": true}"));
}

/**
 * Read a number of the trace.
 * @param text Where to look.
 * @param key What comes before the number.
 * @return The number, or -1 when the key is not there.
 */
static long long read_number(const char* text, const char* key) {
    const char* found = strstr(text, key);

    return found != NULL ? strtoll(found + strlen(key), NULL, 10) : -1;
}

/**
 * The times are microseconds since the trace was turned on, taken when the step begins, and the date is the one of that moment, in
 * UTC (T8). Emptying the trace changes neither (T9).
 */
static void test_times(void) {
    char before[32];
    char after[32];
    char date[32] = "";
    time_t start = time(NULL);

    cs_support_add_state(sm, 9, CS_NO_ID, false, rest);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, 100, true));
    time_t end = time(NULL);
    wait_little();
    cs_remove_state(sm, 9);
    build_robot(wait_little);
    cs_start(sm);
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_save_trace(sm, TRACE_PATH));
    char* text = read_whole(TRACE_PATH);

    strftime(before, sizeof(before), "%Y-%m-%dT%H:%M:%SZ", gmtime(&start));
    strftime(after, sizeof(after), "%Y-%m-%dT%H:%M:%SZ", gmtime(&end));
    TEST_ASSERT_EQUAL_INT(1, sscanf(text, "{\"corstate_trace\": 1, \"date\": \"%31[^\"]\"", date));
    TEST_ASSERT_TRUE(strcmp(before, date) <= 0 && strcmp(date, after) <= 0);

    const char* second = strstr(text, "\n{\"t\": ") + 1;
    const char* third = strstr(second, "\n{\"t\": ") + 1;
    const char* fourth = strstr(third, "\n{\"t\": ") + 1;
    TEST_ASSERT_TRUE(read_number(second, "{\"t\": ") >= 3000);
    TEST_ASSERT_TRUE(read_number(second, "{\"t\": ") < 25000000);
    TEST_ASSERT_TRUE(read_number(fourth, "{\"t\": ") - read_number(third, "{\"t\": ") >= 3000);
}

/**
 * Check a trace that another thread saved: complete lines, times that never go back, and an entry that is not a step only when the
 * file says so.
 * @param text The trace.
 * @param total Receives the number of steps, kept and lost.
 * @return Whether it is right.
 */
static bool is_consistent(const char* text, long long* total) {
    const char* line = strstr(text, "\n");
    long long time = 0;
    *total = read_number(text, "\"lost\": ");

    while (line != NULL && line[1] != '\0') {
        const char* next = strstr(line + 1, "\n");
        const char* repeated = strstr(line + 1, "], \"count\": ");
        long long start = read_number(line + 1, "{\"t\": ");
        bool is_repeated = repeated != NULL && next != NULL && repeated < next;
        long long count = is_repeated ? read_number(repeated, "\"count\": ") : 1;
        long long last = is_repeated ? read_number(repeated, "\"last\": ") : start;
        long long shortest = is_repeated ? read_number(repeated, "\"shortest\": ") : 0;
        long long longest = is_repeated ? read_number(repeated, "\"longest\": ") : 0;

        if (next == NULL || strncmp(line + 1, "{\"t\": ", 6) != 0 || next[-1] != '}' || start < time || last < start || (is_repeated && count < 2)) {
            return false;
        }

        if (shortest > longest || last - start < shortest * (count - 1) || last - start > longest * (count - 1)) {
            return false;
        }

        *total += count;
        time = last;
        line = next;
    }

    return line != NULL;
}

/**
 * Save a trace again and again, with nothing that synchronizes this thread with the one that steps the machine.
 * @param argument The saver.
 * @return NULL.
 */
static void* save_again(void* argument) {
    saver_t* saver = (saver_t*)argument;
    static _Thread_local char text[65536];
    long long before = 0;

    for (int i = 0; i < SAVE_COUNT; i++) {
        atomic_fetch_add_explicit(&saver->change_count, 1, memory_order_relaxed);
        saver->error_count += cs_save_trace(saver->machine, saver->path) != CS_ERR_OK;
        atomic_fetch_add_explicit(&saver->change_count, 1, memory_order_relaxed);
        FILE* file = fopen(saver->path, "rb");
        long long total = 0;
        text[file != NULL ? fread(text, 1, sizeof(text) - 1, file) : 0] = '\0';
        saver->error_count += !is_consistent(text, &total) || total < before;
        before = total;

        if (file != NULL) {
            fclose(file);
        }
    }

    atomic_store(&saver->is_over, 1);

    return NULL;
}

/**
 * Wait for the end of a save that lasts since many steps. A save starts again when steps go too fast for it, so where this thread is
 * much faster than the other one, none would ever end. The order is relaxed, so that it synchronizes nothing and hides nothing from
 * ThreadSanitizer.
 * @param saver The saver.
 * @param watch What was seen of it, completed. This is called after each step.
 */
static void wait_for_slow_save(const saver_t* saver, watch_t* watch) {
    int change_count = atomic_load_explicit(&saver->change_count, memory_order_relaxed);

    watch->step_count = change_count == watch->change_count ? watch->step_count + 1 : 0;
    watch->change_count = change_count;

    while (change_count % 2 == 1 && watch->step_count >= PATIENCE && atomic_load_explicit(&saver->change_count, memory_order_relaxed) == change_count) {
        sched_yield();
    }
}

/**
 * Two threads save the trace of a machine while this one steps it as fast as possible: a machine that waits, then one that jumps through
 * its levels and starts again, in a small and in a larger room (T7). ThreadSanitizer tells what they share without care.
 */
static void test_save_from_other_threads(void) {
    for (int i = 0; i < 4; i++) {
        saver_t savers[] = {{sm, FOLDER "/first", 0, 0, 0}, {sm, FOLDER "/second", 0, 0, 0}};
        watch_t watches[2] = {{0, 0}, {0, 0}};
        pthread_t threads[2];
        long long step_count = 0;
        long long total = 0;

        for (int j = 0; i % 2 == 0 && j < 6; j++) {
            cs_remove_state(sm, j);
            cs_remove_transition(sm, j);
        }

        if (i % 2 == 0) {
            cs_support_add_state(sm, 1, CS_NO_ID, false, rest);
            cs_support_add_transition(sm, 0, CS_INITIAL, 1, always);
            cs_support_add_transition(sm, 1, 1, i == 0 ? 1 : 3, always);
            cs_support_add_state(sm, 2, CS_NO_ID, true, rest);
            cs_support_add_state(sm, 3, 2, false, rest);
            cs_support_add_transition(sm, 2, 3, i == 0 ? 3 : -2, always);
            cs_support_add_transition(sm, 3, 2, CS_FINAL, always);
        }

        TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_OK, cs_check_state_machine_integrity(sm, true), cs_get_error(sm)->message);
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, i % 2 == 0 ? 4 : 500, true));

        for (int j = 0; j < 2; j++) {
            TEST_ASSERT_EQUAL_INT(0, pthread_create(&threads[j], NULL, save_again, &savers[j]));
        }

        while (atomic_load(&savers[0].is_over) == 0 || atomic_load(&savers[1].is_over) == 0) {
            if (cs_step(sm) != CS_STATUS_RUNNING) {
                cs_restart(sm);
            }
            step_count++;
            wait_for_slow_save(&savers[0], &watches[0]);
            wait_for_slow_save(&savers[1], &watches[1]);
        }

        for (int j = 0; j < 2; j++) {
            pthread_join(threads[j], NULL);
            TEST_ASSERT_EQUAL_INT(0, savers[j].error_count);
        }

        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_save_trace(sm, TRACE_PATH));
        TEST_ASSERT_TRUE(is_consistent(read_whole(TRACE_PATH), &total));
        TEST_ASSERT_EQUAL_INT64(step_count, total);
        remove(FOLDER "/first");
        remove(FOLDER "/second");
    }
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_bytes);
    RUN_TEST(test_blocked_message);
    RUN_TEST(test_other_messages);
    RUN_TEST(test_handler_apart);
    RUN_TEST(test_starts);
    RUN_TEST(test_first_line);
    RUN_TEST(test_changes);
    RUN_TEST(test_refused_later);
    RUN_TEST(test_errors);
    RUN_TEST(test_cannot_write);
    RUN_TEST(test_other_files);
    RUN_TEST(test_save_inside);
    RUN_TEST(test_times);
    RUN_TEST(test_save_from_other_threads);

    return UNITY_END();
}
