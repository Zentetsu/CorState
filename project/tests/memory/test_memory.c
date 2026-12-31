/*
 * File: test_memory.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:34 pm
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

#include <stdio.h>
#include <stdlib.h>

#include "corstate/corstate.h"
#include "unity.h"

/* The library is compiled for this program with malloc, calloc, realloc and free replaced by the functions
 * below (project/tests/CMakeLists.txt). The memory that the C library takes by itself, for
 * open_memstream for example, is not counted: test_step does it. */
static int live_count = 0;
static int allowed_count = -1; /* the allocations still accepted, or a negative number for all */

/**
 * Accept every allocation before each test.
 */
void setUp(void) { allowed_count = -1; }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Count an allocation, and decide whether it is accepted.
 * @return Whether it is accepted.
 */
static bool accept_allocation(void) {
    if (allowed_count == 0) {
        return false;
    }
    if (allowed_count > 0) {
        allowed_count--;
    }

    return true;
}

/**
 * Take the place of malloc in the library.
 * @param size The size.
 * @return The memory, or NULL.
 */
void* test_malloc(size_t size) {
    void* memory = accept_allocation() ? malloc(size) : NULL;
    live_count += memory != NULL;

    return memory;
}

/**
 * Take the place of calloc in the library.
 * @param count The number of elements.
 * @param size The size of an element.
 * @return The memory, or NULL.
 */
void* test_calloc(size_t count, size_t size) {
    void* memory = accept_allocation() ? calloc(count, size) : NULL;
    live_count += memory != NULL;

    return memory;
}

/**
 * Take the place of realloc in the library.
 * @param memory The memory to change, or NULL.
 * @param size The size.
 * @return The memory, or NULL.
 */
void* test_realloc(void* memory, size_t size) {
    bool is_new = memory == NULL;
    void* changed = accept_allocation() ? realloc(memory, size) : NULL;
    live_count += is_new && changed != NULL;

    return changed;
}

/**
 * Take the place of free in the library.
 * @param memory The memory, or NULL.
 */
void test_free(void* memory) {
    live_count -= memory != NULL;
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
static void test_remove_frees(void) {
    cs_state_machine_t* sm = cs_create_state_machine("memory");
    int live = live_count;

    cs_add_state(sm, cs_create_state(1));
    cs_add_transition(sm, cs_create_transition(1));
    TEST_ASSERT_TRUE(live_count > live);

    cs_remove_state(sm, 1);
    cs_remove_transition(sm, 1);
    cs_remove_state(sm, 1);
    cs_remove_transition(sm, 1);
    TEST_ASSERT_EQUAL_INT(live, live_count);

    cs_free_state_machine(&sm);
}

/**
 * Creating a machine without memory gives NULL and keeps nothing, whichever allocation is refused.
 */
static void test_create_without_memory(void) {
    int live = live_count;
    cs_state_machine_t* sm = NULL;
    int allowed = 0;

    for (; sm == NULL && allowed < 100; allowed++) {
        TEST_ASSERT_EQUAL_INT(live, live_count);
        allowed_count = allowed;
        sm = cs_create_state_machine("memory");
    }

    TEST_ASSERT_TRUE(allowed > 1);
    TEST_ASSERT_NOT_NULL(sm);
    cs_free_state_machine(&sm);
    TEST_ASSERT_EQUAL_INT(live, live_count);
}

/**
 * Adding a state or a transition without memory is reported, and it still belongs to the caller.
 */
static void test_add_without_memory(void) {
    cs_state_machine_t* sm = cs_create_state_machine("memory");
    cs_state_t* state = cs_create_state(1);
    cs_transition_t* transition = cs_create_transition(1);
    int live = live_count;

    for (int allowed = 0; allowed < 2; allowed++) {
        allowed_count = allowed;
        TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_MEMORY, cs_add_state(sm, state));
        allowed_count = allowed;
        TEST_ASSERT_EQUAL_HEX(CS_ERR_NO_MEMORY, cs_add_transition(sm, transition));
        TEST_ASSERT_EQUAL_INT(live, live_count);
    }

    cs_free_state(&state);
    cs_free_transition(&transition);
    cs_free_state_machine(&sm);
}

/**
 * Loading without memory is an error, whichever allocation is refused, nothing is lost, and the machine can be loaded
 * afterwards.
 */
static void test_load_without_memory(void) {
    cs_state_machine_t* sm = cs_create_state_machine("memory");
    cs_err_t error = CS_ERR_NO_MEMORY;
    int allowed = 0;
    int live = live_count;

    for (; error != CS_ERR_OK && allowed < 1000; allowed++) {
        allowed_count = allowed;
        error = cs_load_json_file(sm, CS_TEST_DATA_DIR "/everything.json", false);
        TEST_ASSERT_EQUAL_HEX(error, cs_get_error(sm)->code);
        TEST_ASSERT_TRUE(error == CS_ERR_OK || error == CS_ERR_NO_MEMORY);
    }

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, error);
    TEST_ASSERT_TRUE(allowed > 50);
    cs_free_state_machine(&sm);
    TEST_ASSERT_TRUE(live_count < live);
}

/**
 * Turning on a trace without memory is reported, and the one that was on goes on. Saving without memory is reported too, and the file
 * is not touched. Nothing is lost, whichever allocation is refused.
 */
static void test_trace_without_memory(void) {
    const char* const path = CS_TEST_OUTPUT_DIR "/test_memory.trace.jsonl";
    cs_state_machine_t* sm = cs_create_state_machine("memory");
    cs_err_t error = CS_ERR_NO_MEMORY;
    int allowed = 0;
    int live = live_count;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_load_json_file(sm, CS_TEST_DATA_DIR "/everything.json", false));
    remove(path);

    for (int i = 0; i < 2; i++) {
        int before = live_count;

        for (allowed = 0, error = CS_ERR_NO_MEMORY; error != CS_ERR_OK && allowed < 100; allowed++) {
            allowed_count = allowed;
            error = cs_start_trace(sm, 20, true);
            allowed_count = -1;
            TEST_ASSERT_TRUE(error == CS_ERR_OK || (error == CS_ERR_NO_MEMORY && live_count == before));
        }

        TEST_ASSERT_TRUE(error == CS_ERR_OK && allowed > 2);
        TEST_ASSERT_EQUAL_INT(before + (i == 0 ? allowed - 1 : 0), live_count);
    }

    TEST_ASSERT_EQUAL_INT(CS_STATUS_ERROR, cs_start(sm));
    int traced = live_count;

    for (allowed = 0, error = CS_ERR_NO_MEMORY; error != CS_ERR_OK && allowed < 100; allowed++) {
        FILE* file = fopen(path, "r");
        TEST_ASSERT_NULL(file);
        allowed_count = allowed;
        error = cs_save_trace(sm, path);
        TEST_ASSERT_TRUE(error == CS_ERR_OK || error == CS_ERR_NO_MEMORY);
        TEST_ASSERT_EQUAL_INT(traced, live_count);
        TEST_ASSERT_EQUAL_HEX(CS_ERR_BLOCKED, cs_get_error(sm)->code);
    }

    TEST_ASSERT_TRUE(error == CS_ERR_OK && allowed > 5);
    TEST_ASSERT_EQUAL_INT(0, remove(path));
    cs_free_state_machine(&sm);
    TEST_ASSERT_TRUE(live_count < live);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_remove_frees);
    RUN_TEST(test_create_without_memory);
    RUN_TEST(test_add_without_memory);
    RUN_TEST(test_load_without_memory);
    RUN_TEST(test_trace_without_memory);

    return UNITY_END();
}
