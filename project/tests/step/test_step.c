/*
 * File: test_step.c
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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
#include "step/stepTrap.h"
#include "unity.h"

static StateMachine* sm = NULL;
static int stepCount = 0;
static int refusedCount = 0;
static int eventCount = 0;
static void* volatile kept = NULL; /* what a planted call gives, so that the compiler cannot remove it */

/**
 * Load the machine before each test. It takes and frees memory, which the trap does not see as it is not set.
 */
void setUp(void) {
    sm = csCreateStateMachine("step");
    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/everything.json", false), csGetError(sm)->m_message);
}

/**
 * Free the machine after each test.
 */
void tearDown(void) { csFreeStateMachine(&sm); }

/**
 * The action that the file names. It makes calls that are refused from inside a step (B21).
 */
CS_ACTION(memoryAction) {
    StateMachine* machine = sm;

    refusedCount += csStep(machine) == CS_STATUS_ERROR;
    refusedCount += csLoadJSONFile(machine, "none.json", false) == CS_ERR_NESTED_CALL;
    csFreeStateMachine(&machine);
    refusedCount += machine == sm;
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
 * @param userData Not used.
 */
static void countEvent(const StateMachine* machine, const CsEvent* event, void* userData) { eventCount++; }

/**
 * Run the machine twice up to its error, then once with a stop request: jumps, exits, interrupts, a blocked state, a stop,
 * a step after the end and refused calls. The process ends at once if one of them is not reached.
 */
static void runEverything(void) {
    csSetReportHandler(sm, countEvent, NULL);

    for (int i = 0; i < 2; i++) {
        csRestart(sm);
        while (csStep(sm) == CS_STATUS_RUNNING) {
            stepCount++;
        }
    }

    csRestart(sm);
    csStep(sm);
    csStep(sm);
    csStop(sm);

    if (csStep(sm) != CS_STATUS_FINISHED || csStep(sm) != CS_STATUS_FINISHED || stepCount != 10 || refusedCount != 42 || eventCount == 0) {
        abort();
    }
}

/**
 * A step takes no memory, opens no file, prints nothing, and makes no other system call (B18).
 */
static void testStepUsesNothing(void) { TEST_ASSERT_EQUAL_INT(TRAP_NOTHING, runInTrap(runEverything)); }

/**
 * It is still true when the steps are recorded, grouped or not, with room for all of them or for some only (T2).
 */
static void testRecordedStepUsesNothing(void) {
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csStartTrace(sm, i < 2 ? 5 : 1000, i % 2 == 0));
        TEST_ASSERT_EQUAL_INT(TRAP_NOTHING, runInTrap(runEverything));
    }
}

/**
 * Take memory directly.
 */
static void plantMalloc(void) { kept = malloc(10); }

/**
 * Give memory back.
 */
static void plantFree(void) { free(kept); }

/**
 * Take aligned memory.
 */
static void plantAlignedAlloc(void) { kept = aligned_alloc(64, 64); }

/**
 * Take memory through strdup.
 */
static void plantStrdup(void) { kept = strdup("text"); }

/**
 * Take memory through a stream in memory, as the checks of a machine do.
 */
static void plantMemoryStream(void) {
    static char* text = NULL;
    static size_t size = 0;
    kept = open_memstream(&text, &size);
}

/**
 * Take memory from the system.
 */
static void plantMmap(void) { kept = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); }

/**
 * Open a file with open.
 */
static void plantOpen(void) { stepCount += open("/dev/null", O_RDONLY); }

/**
 * Open a file with openat.
 */
static void plantOpenat(void) { stepCount += openat(AT_FDCWD, "/dev/null", O_RDONLY); }

/**
 * Open a file with fopen.
 */
static void plantFopen(void) { kept = fopen("/dev/null", "r"); }

/**
 * Open a folder.
 */
static void plantOpendir(void) { kept = opendir("/"); }

/**
 * Create a file in memory.
 */
static void plantMemfd(void) { stepCount += memfd_create("planted", 0); }

/**
 * Print with printf.
 */
static void plantPrintf(void) { printf("planted\n"); }

/**
 * Print with fputs on the error output.
 */
static void plantError(void) { fputs("planted\n", stderr); }

/**
 * Print without the C library.
 */
static void plantWrite(void) { stepCount += (int)write(STDERR_FILENO, "planted\n", 8); }

/**
 * The trap sees each kind of call that a step may not make, so its silence proves something.
 */
static void testTrapSeesEverything(void) {
    void (*const memory[])(void) = {plantMalloc, plantFree, plantAlignedAlloc, plantStrdup, plantMemoryStream};
    void (*const system[])(void) = {plantMmap, plantOpen, plantOpenat, plantFopen, plantOpendir, plantMemfd, plantPrintf, plantError, plantWrite};

    for (size_t i = 0; i < sizeof(memory) / sizeof(memory[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(TRAP_MEMORY, runInTrap(memory[i]), "memory");
    }

    for (size_t i = 0; i < sizeof(system) / sizeof(system[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(TRAP_SYSTEM, runInTrap(system[i]), "system");
    }
}

/**
 * Run the tests of a step.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testTrapSeesEverything);
    RUN_TEST(testStepUsesNothing);
    RUN_TEST(testRecordedStepUsesNothing);

    return UNITY_END();
}
