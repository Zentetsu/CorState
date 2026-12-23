/*
 * File: test_memory.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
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

#include <stdio.h>
#include <stdlib.h>

#include "corstate/corstate.h"
#include "unity.h"

/* The library is compiled for this program with malloc, calloc, realloc and free replaced by the functions
 * below (project/tests/CMakeLists.txt). The memory that the C library takes by itself, for
 * open_memstream for example, is not counted: test_step does it. */
static int liveCount = 0;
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
 * The action that the file names.
 */
CS_ACTION(memoryAction) {}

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
 * Loading without memory is an error, whichever allocation is refused, nothing is lost, and the machine can be loaded
 * afterwards.
 */
static void testLoadWithoutMemory(void) {
    StateMachine* sm = csCreateStateMachine("memory");
    CsError error = CS_ERR_NO_MEMORY;
    int allowed = 0;
    int live = liveCount;

    for (; error != CS_ERR_OK && allowed < 1000; allowed++) {
        allowedCount = allowed;
        error = csLoadJSONFile(sm, CS_TEST_DATA_DIR "/everything.json", false);
        TEST_ASSERT_EQUAL_HEX(error, csGetError(sm)->m_code);
        TEST_ASSERT_TRUE(error == CS_ERR_OK || error == CS_ERR_NO_MEMORY);
    }

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, error);
    TEST_ASSERT_TRUE(allowed > 50);
    csFreeStateMachine(&sm);
    TEST_ASSERT_TRUE(liveCount < live);
}

/**
 * Turning on a trace without memory is reported, and the one that was on goes on. Saving without memory is reported too, and the file
 * is not touched. Nothing is lost, whichever allocation is refused.
 */
static void testTraceWithoutMemory(void) {
    const char* const path = CS_TEST_OUTPUT_DIR "/test_memory.trace.jsonl";
    StateMachine* sm = csCreateStateMachine("memory");
    CsError error = CS_ERR_NO_MEMORY;
    int allowed = 0;
    int live = liveCount;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/everything.json", false));
    remove(path);

    for (int i = 0; i < 2; i++) {
        int before = liveCount;

        for (allowed = 0, error = CS_ERR_NO_MEMORY; error != CS_ERR_OK && allowed < 100; allowed++) {
            allowedCount = allowed;
            error = csStartTrace(sm, 20, true);
            allowedCount = -1;
            TEST_ASSERT_TRUE(error == CS_ERR_OK || (error == CS_ERR_NO_MEMORY && liveCount == before));
        }

        TEST_ASSERT_TRUE(error == CS_ERR_OK && allowed > 2);
        TEST_ASSERT_EQUAL_INT(before + (i == 0 ? allowed - 1 : 0), liveCount);
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, csStart(sm));
    int traced = liveCount;

    for (allowed = 0, error = CS_ERR_NO_MEMORY; error != CS_ERR_OK && allowed < 100; allowed++) {
        FILE* file = fopen(path, "r");
        TEST_ASSERT_NULL(file);
        allowedCount = allowed;
        error = csSaveTrace(sm, path);
        TEST_ASSERT_TRUE(error == CS_ERR_OK || error == CS_ERR_NO_MEMORY);
        TEST_ASSERT_EQUAL_INT(traced, liveCount);
        TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, csGetError(sm)->m_code);
    }

    TEST_ASSERT_TRUE(error == CS_ERR_OK && allowed > 5);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
    csFreeStateMachine(&sm);
    TEST_ASSERT_TRUE(liveCount < live);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testRemoveFrees);
    RUN_TEST(testCreateWithoutMemory);
    RUN_TEST(testAddWithoutMemory);
    RUN_TEST(testLoadWithoutMemory);
    RUN_TEST(testTraceWithoutMemory);

    return UNITY_END();
}
