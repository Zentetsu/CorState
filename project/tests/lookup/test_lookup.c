/*
 * File: test_lookup.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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

#include <stddef.h>

#include "corstate/corstate.h"
#include "loader/lookup.h"
#include "support/support.h"
#include "unity.h"

/* Declared here, as unistd.h also declares getpgrp, whose name is given to an action below. */
extern int pause(void);

/**
 * Forget the calls before each test.
 */
void setUp(void) { cs_support_clear_log(); }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * An action of the program.
 */
CS_ACTION(lookupAction) { cs_support_add_to_log("action"); }

/**
 * An evaluation of the program.
 * @return 5.
 */
CS_EVALUATION(lookupEvaluation) { return 5; }

/**
 * An action with the name of a function of the C library.
 */
CS_ACTION(getpgrp) { cs_support_add_to_log("mine"); }

/**
 * An action written by hand.
 */
void cs_action_lookup_by_hand(void) { cs_support_add_to_log("hand"); }

/**
 * A function that has neither the macro nor its symbol, as before version 1.6 of the rules.
 */
void lookup_old(void) { cs_support_add_to_log("old"); }

/**
 * An action that cannot be found, because it is static.
 */
static void lookup_hidden(void) { cs_support_add_to_log("hidden"); }

/**
 * Check that nothing is found under a name, neither as an action nor as an evaluation.
 * @param name The name.
 */
static void assert_missing(const char* name) {
    void (*action)(void) = lookup_hidden;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_MISSING_FUNCTION, cs_lookup_find_action(name, &action), name);
    TEST_ASSERT_TRUE(action == lookup_hidden);
    TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_MISSING_FUNCTION, cs_lookup_find_evaluation(name, &evaluation), name);
    TEST_ASSERT_TRUE(evaluation == NULL);
}

/**
 * An action is found by its name, and is the right one, whatever its name is elsewhere (B13).
 */
static void test_find_action(void) {
    void (*action)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_action("lookupAction", &action));
    TEST_ASSERT_TRUE(action == lookupAction);
    action();
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_action("getpgrp", &action));
    action();
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_action("lookup_by_hand", &action));
    action();
    TEST_ASSERT_EQUAL_STRING("action mine hand", cs_support_get_log());
}

/**
 * An evaluation is found by its name, and is the right one.
 */
static void test_find_evaluation(void) {
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_evaluation("lookupEvaluation", &evaluation));
    TEST_ASSERT_EQUAL_INT(5, evaluation());
}

/**
 * A name leads only to a function of its kind: an action is not an evaluation, nor the other way round (B13).
 */
static void test_other_kind(void) {
    void (*action)(void) = NULL;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, cs_lookup_find_action("lookupEvaluation", &action));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, cs_lookup_find_evaluation("lookupAction", &evaluation));
}

/**
 * What does not have the symbol is missing: an unknown name, a static function, a function with its plain symbol.
 */
static void test_missing(void) {
    lookup_hidden();
    lookup_old();
    assert_missing("lookup_unknown");
    assert_missing("lookup_hidden");
    assert_missing("lookup_old");
    assert_missing("");
}

/**
 * The functions and the variables of the libraries that the program uses are missing like any other name, even when the
 * program holds an address of its own for one of them, as when it is not position independent (test_lookup_fixed).
 */
static void test_library_names(void) {
    const char* const names[] = {"pause", "exit", "environ", "getppid", "main", "cs_start", "dlsym"};
    int (*const volatile taken)(void) = pause;

    TEST_ASSERT_TRUE(taken != NULL);
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        assert_missing(names[i]);
    }
}

/**
 * The functions of the user may be in a shared library.
 */
static void test_user_library(void) {
    void (*action)(void) = NULL;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_action("libraryAction", &action));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, cs_lookup_find_evaluation("libraryEvaluation", &evaluation));
    TEST_ASSERT_EQUAL_INT(6, evaluation());
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_find_action);
    RUN_TEST(test_find_evaluation);
    RUN_TEST(test_other_kind);
    RUN_TEST(test_missing);
    RUN_TEST(test_library_names);
    RUN_TEST(test_user_library);

    return UNITY_END();
}
