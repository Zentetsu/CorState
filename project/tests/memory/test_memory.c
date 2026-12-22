/*
 * File: test_memory.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Tue Dec 22 2026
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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "corstate/corstate.h"
#include "support/support.h"
#include "unity.h"

/* The library is compiled for this program with malloc, calloc, realloc, free and fopen replaced by the functions
 * below (project/tests/CMakeLists.txt). This file and support.c use the real ones. */
static int allocationCount = 0;
static int liveCount = 0;
static int openCount = 0;
static int allowedCount = -1; /* the allocations still accepted, or a negative number for all */

/**
 * Accept every allocation before each test.
 */
void setUp(void) { allowedCount = -1; }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Count an allocation, and decide whether it is accepted.
 * @return Whether it is accepted.
 */
static bool acceptAllocation(void) {
    allocationCount++;

    if (allowedCount == 0) {
        return false;
    }
    if (allowedCount > 0) {
        allowedCount--;
    }

    return true;
}

/**
 * Take the place of malloc in the library.
 * @param size The size.
 * @return The memory, or NULL.
 */
void* testMalloc(size_t size) {
    void* memory = acceptAllocation() ? malloc(size) : NULL;
    liveCount += memory != NULL;

    return memory;
}

/**
 * Take the place of calloc in the library.
 * @param count The number of elements.
 * @param size The size of an element.
 * @return The memory, or NULL.
 */
void* testCalloc(size_t count, size_t size) {
    void* memory = acceptAllocation() ? calloc(count, size) : NULL;
    liveCount += memory != NULL;

    return memory;
}

/**
 * Take the place of realloc in the library.
 * @param memory The memory to change, or NULL.
 * @param size The size.
 * @return The memory, or NULL.
 */
void* testRealloc(void* memory, size_t size) {
    bool isNew = memory == NULL;
    void* changed = acceptAllocation() ? realloc(memory, size) : NULL;
    liveCount += isNew && changed != NULL;

    return changed;
}

/**
 * Take the place of free in the library.
 * @param memory The memory, or NULL.
 */
void testFree(void* memory) {
    liveCount -= memory != NULL;
    free(memory);
}

/**
 * Take the place of fopen in the library.
 * @param path The path to the file.
 * @param mode The mode.
 * @return The file, or NULL.
 */
FILE* testFopen(const char* path, const char* mode) {
    openCount++;

    return fopen(path, mode);
}

/**
 * The action that the file names.
 */
void memoryAction(void) {}

/**
 * The evaluation that the file names.
 * @return 1, always true.
 */
int memoryAlways(void) { return 1; }

/**
 * The evaluation of a transition that is never taken.
 * @return 0.
 */
int memoryNever(void) { return 0; }

/* 1 -> 2 { 3 { 4 } }: a jump from 1 to 4, the exits of 3 and 2, the interrupt of 2, then the blocked state 5. */
static const char* machine =
    "{\"SM\": {\"StateMachine\": {\"State\": {"
    "\"s1\": {\"id\": 1, \"action\": \"memoryAction\", \"encapsulation\": false},"
    "\"s2\": {\"id\": 2, \"action\": \"memoryAction\", \"encapsulation\": true},"
    "\"s3\": {\"id\": 3, \"action\": \"memoryAction\", \"encapsulation\": true, \"parent\": 2},"
    "\"s4\": {\"id\": 4, \"action\": \"memoryAction\", \"encapsulation\": false, \"parent\": 3},"
    "\"the_state_with_the_longest_name\": {\"id\": 5, \"action\": \"memoryAction\", \"encapsulation\": false}"
    "}, \"Transition\": {"
    "\"in\": {\"id\": 0, \"id_in\": \"inf\", \"id_out\": 1, \"evaluation\": \"memoryAlways\"},"
    "\"jump\": {\"id\": 1, \"id_in\": 1, \"id_out\": 4, \"evaluation\": \"memoryAlways\"},"
    "\"exit3\": {\"id\": 2, \"id_in\": 4, \"id_out\": -3, \"evaluation\": \"memoryAlways\"},"
    "\"exit2\": {\"id\": 3, \"id_in\": 3, \"id_out\": -2, \"evaluation\": \"memoryAlways\"},"
    "\"stop\": {\"id\": 4, \"id_in\": 2, \"id_out\": \"inf\", \"interrupt\": true, \"evaluation\": \"memoryNever\"},"
    "\"next\": {\"id\": 5, \"id_in\": 2, \"id_out\": 5, \"evaluation\": \"memoryAlways\"},"
    "\"out\": {\"id\": 6, \"id_in\": 5, \"id_out\": \"inf\", \"evaluation\": \"memoryNever\"}"
    "}}}}";

/**
 * Run the machine twice up to its error, then once with a stop request.
 * @param sm The state machine.
 * @return The number of steps.
 */
static int runEverything(StateMachine* sm) {
    int steps = 0;

    for (int i = 0; i < 2; i++) {
        csRestart(sm);
        while (csStep(sm) == CS_STATUS_RUNNING) {
            steps++;
        }
    }

    csRestart(sm);
    csStep(sm);
    csStep(sm);
    csStop(sm);
    csStep(sm);

    return steps;
}

/**
 * A step allocates and frees nothing, opens no file and prints nothing (B18): with jumps, exits, interrupts, an error
 * and a stop. The standard outputs are sent to a file, whose size must stay 0. No assertion is made while they are.
 */
static void testStepUsesNothing(void) {
    StateMachine* sm = csCreateStateMachine("memory");
    const char* path = writeFile(machine);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CS_ERR_OK, csLoadJSONFile(sm, path, false), csGetError(sm)->m_message);
    remove(path);
    TEST_ASSERT_TRUE(allocationCount > 0);
    TEST_ASSERT_TRUE(openCount > 0);

    fflush(NULL);
    FILE* capture = tmpfile();
    TEST_ASSERT_NOT_NULL(capture);
    int output = dup(STDOUT_FILENO);
    int errors = dup(STDERR_FILENO);
    dup2(fileno(capture), STDOUT_FILENO);
    dup2(fileno(capture), STDERR_FILENO);

    int allocations = allocationCount;
    int live = liveCount;
    int opened = openCount;
    int steps = runEverything(sm);
    allocations = allocationCount - allocations;
    live = liveCount - live;
    opened = openCount - opened;

    fflush(NULL);
    long printed = lseek(fileno(capture), 0, SEEK_END);
    dup2(output, STDOUT_FILENO);
    dup2(errors, STDERR_FILENO);
    close(output);
    close(errors);
    fclose(capture);

    TEST_ASSERT_EQUAL_INT(10, steps);
    TEST_ASSERT_EQUAL_INT(0, allocations);
    TEST_ASSERT_EQUAL_INT(0, live);
    TEST_ASSERT_EQUAL_INT(0, opened);
    TEST_ASSERT_EQUAL_INT(0, printed);
    csFreeStateMachine(&sm);
}

/**
 * Removing a state or a transition frees it, with everything the machine kept for it.
 */
static void testRemoveFrees(void) {
    StateMachine* sm = csCreateStateMachine("memory");
    int live = liveCount;

    csAddState(sm, csCreateState(1));
    csAddTransition(sm, csCreateTransition(1));
    TEST_ASSERT_TRUE(liveCount > live);

    csRemoveState(sm, 1);
    csRemoveTransition(sm, 1);
    csRemoveState(sm, 1);
    csRemoveTransition(sm, 1);
    TEST_ASSERT_EQUAL_INT(live, liveCount);

    csFreeStateMachine(&sm);
}

/**
 * Creating a machine without memory gives NULL and keeps nothing, whichever allocation is refused.
 */
static void testCreateWithoutMemory(void) {
    int live = liveCount;
    StateMachine* sm = NULL;
    int allowed = 0;

    for (; sm == NULL && allowed < 100; allowed++) {
        TEST_ASSERT_EQUAL_INT(live, liveCount);
        allowedCount = allowed;
        sm = csCreateStateMachine("memory");
    }

    TEST_ASSERT_TRUE(allowed > 1);
    TEST_ASSERT_NOT_NULL(sm);
    csFreeStateMachine(&sm);
    TEST_ASSERT_EQUAL_INT(live, liveCount);
}

/**
 * Adding a state or a transition without memory is reported, and it still belongs to the caller.
 */
static void testAddWithoutMemory(void) {
    StateMachine* sm = csCreateStateMachine("memory");
    State* state = csCreateState(1);
    Transition* transition = csCreateTransition(1);
    int live = liveCount;

    for (int allowed = 0; allowed < 2; allowed++) {
        allowedCount = allowed;
        TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_MEMORY, csAddState(sm, state));
        allowedCount = allowed;
        TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_MEMORY, csAddTransition(sm, transition));
        TEST_ASSERT_EQUAL_INT(live, liveCount);
    }

    csFreeState(&state);
    csFreeTransition(&transition);
    csFreeStateMachine(&sm);
}

/**
 * Loading without memory is an error, whichever allocation is refused, and the machine can be loaded afterwards.
 */
static void testLoadWithoutMemory(void) {
    StateMachine* sm = csCreateStateMachine("memory");
    const char* path = writeFile(machine);
    CsError error = CS_ERR_NO_MEMORY;
    int allowed = 0;

    for (; error != CS_ERR_OK && allowed < 1000; allowed++) {
        allowedCount = allowed;
        error = csLoadJSONFile(sm, path, false);
        TEST_ASSERT_EQUAL_HEX(error, csGetError(sm)->m_code);
    }

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, error);
    TEST_ASSERT_TRUE(allowed > 50);
    remove(path);
    csFreeStateMachine(&sm);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testStepUsesNothing);
    RUN_TEST(testRemoveFrees);
    RUN_TEST(testCreateWithoutMemory);
    RUN_TEST(testAddWithoutMemory);
    RUN_TEST(testLoadWithoutMemory);

    return UNITY_END();
}
