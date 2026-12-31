/*
 * File: test_step.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

/* For memfd_create. */
#define _GNU_SOURCE

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "corstate/corstate.h"
#include "step/step_trap.h"
#include "unity.h"

static cs_state_machine_t* sm = NULL;
static int step_count = 0;
static int refused_count = 0;
static int event_count = 0;
static void* volatile kept = NULL; /* what a planted call gives, so that the compiler cannot remove it */

/**
 * Load the machine before each test. It takes and frees memory, which the trap does not see as it is not set.
 */
void setUp(void) {
    sm = cs_create_state_machine("step");
    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/everything.json", false), cs_get_error(sm)->message);
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { cs_free_state_machine(&sm); }

/**
 * The action that the file names. It makes calls that are refused from inside a step (B21).
 */
CS_ACTION(memoryAction) {
    cs_state_machine_t* machine = sm;

    refused_count += cs_step(machine) == CS_STATUS_ERROR;
    refused_count += cs_load_json_file(machine, "none.json", false) == CS_ERR_NESTED_CALL;
    cs_free_state_machine(&machine);
    refused_count += machine == sm;
}

/**
 * The evaluation that the file names.
 * @return 1, always true.
 */
CS_EVALUATION(memoryAlways) { return 1; }

/**
 * The evaluation of a transition that is never taken.
 * @return 0.
 */
CS_EVALUATION(memoryNever) { return 0; }

/**
 * Count the reports.
 * @param machine The machine that reports.
 * @param event The event.
 * @param user_data Not used.
 */
static void count_event(const cs_state_machine_t* machine, const cs_event_t* event, void* user_data) { event_count++; }

/**
 * Run the machine twice up to its error, then once with a stop request: jumps, exits, interrupts, a blocked state, a stop,
 * a step after the end and refused calls. The process ends at once if one of them is not reached.
 */
static void run_everything(void) {
    cs_set_report_handler(sm, count_event, NULL);

    for (int i = 0; i < 2; i++) {
        cs_restart(sm);
        while (cs_step(sm) == CS_STATUS_RUNNING) {
            step_count++;
        }
    }

    cs_restart(sm);
    cs_step(sm);
    cs_step(sm);
    cs_stop(sm);

    if (cs_step(sm) != CS_STATUS_FINISHED || cs_step(sm) != CS_STATUS_FINISHED || step_count != 10 || refused_count != 42 || event_count == 0) {
        abort();
    }
}

/**
 * A step takes no memory, opens no file, prints nothing, and makes no other system call (B18).
 */
static void test_step_uses_nothing(void) { TEST_ASSERT_EQUAL_INT(TRAP_NOTHING, cs_step_trap_run(run_everything)); }

/**
 * It is still true when the steps are recorded, grouped or not, with room for all of them or for some only (T2).
 */
static void test_recorded_step_uses_nothing(void) {
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_start_trace(sm, i < 2 ? 5 : 1000, i % 2 == 0));
        TEST_ASSERT_EQUAL_INT(TRAP_NOTHING, cs_step_trap_run(run_everything));
    }
}

/**
 * Take memory directly.
 */
static void plant_malloc(void) { kept = malloc(10); }

/**
 * Give memory back.
 */
static void plant_free(void) { free(kept); }

/**
 * Take aligned memory.
 */
static void plant_aligned_alloc(void) { kept = aligned_alloc(64, 64); }

/**
 * Take memory through strdup.
 */
static void plant_strdup(void) { kept = strdup("text"); }

/**
 * Take memory through a stream in memory, as the checks of a machine do.
 */
static void plant_memory_stream(void) {
    static char* text = NULL;
    static size_t size = 0;
    kept = open_memstream(&text, &size);
}

/**
 * Take memory from the system.
 */
static void plant_mmap(void) { kept = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); }

/**
 * Open a file with open.
 */
static void plant_open(void) { step_count += open("/dev/null", O_RDONLY); }

/**
 * Open a file with openat.
 */
static void plant_openat(void) { step_count += openat(AT_FDCWD, "/dev/null", O_RDONLY); }

/**
 * Open a file with fopen.
 */
static void plant_fopen(void) { kept = fopen("/dev/null", "r"); }

/**
 * Open a folder.
 */
static void plant_opendir(void) { kept = opendir("/"); }

/**
 * Create a file in memory.
 */
static void plant_memfd(void) { step_count += memfd_create("planted", 0); }

/**
 * Print with printf.
 */
static void plant_printf(void) { printf("planted\n"); }

/**
 * Print with fputs on the error output.
 */
static void plant_error(void) { fputs("planted\n", stderr); }

/**
 * Print without the C library.
 */
static void plant_write(void) { step_count += (int)write(STDERR_FILENO, "planted\n", 8); }

/**
 * The trap sees each kind of call that a step may not make, so its silence proves something.
 */
static void test_trap_sees_everything(void) {
    void (*const memory[])(void) = {plant_malloc, plant_free, plant_aligned_alloc, plant_strdup, plant_memory_stream};
    void (*const system[])(void) = {plant_mmap, plant_open, plant_openat, plant_fopen, plant_opendir, plant_memfd, plant_printf, plant_error, plant_write};

    for (size_t i = 0; i < sizeof(memory) / sizeof(memory[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(TRAP_MEMORY, cs_step_trap_run(memory[i]), "memory");
    }

    for (size_t i = 0; i < sizeof(system) / sizeof(system[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(TRAP_SYSTEM, cs_step_trap_run(system[i]), "system");
    }
}

/**
 * Run the tests of a step.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_trap_sees_everything);
    RUN_TEST(test_step_uses_nothing);
    RUN_TEST(test_recorded_step_uses_nothing);

    return UNITY_END();
}
