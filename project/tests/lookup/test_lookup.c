/*
 * File: test_lookup.c
 * Created Date: Tuesday, December 22nd 2026, 4:08:16 pm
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
void setUp(void) { clearLog(); }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * An action of the program.
 */
CS_ACTION(lookupAction) { addToLog("action"); }

/**
 * An evaluation of the program.
 * @return 5.
 */
CS_EVALUATION(lookupEvaluation) { return 5; }

/**
 * An action with the name of a function of the C library.
 */
CS_ACTION(getpgrp) { addToLog("mine"); }

/**
 * An action written by hand.
 */
void csAction_lookupByHand(void) { addToLog("hand"); }

/**
 * A function that has neither the macro nor its symbol, as before version 1.6 of the rules.
 */
void lookupOld(void) { addToLog("old"); }

/**
 * An action that cannot be found, because it is static.
 */
static void lookupHidden(void) { addToLog("hidden"); }

/**
 * Check that nothing is found under a name, neither as an action nor as an evaluation.
 * @param name The name.
 */
static void assertMissing(const char* name) {
    void (*action)(void) = lookupHidden;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_MISSING_FUNCTION, findAction(name, &action), name);
    TEST_ASSERT_TRUE(action == lookupHidden);
    TEST_ASSERT_EQUAL_HEX_MESSAGE(CS_ERR_MISSING_FUNCTION, findEvaluation(name, &evaluation), name);
    TEST_ASSERT_TRUE(evaluation == NULL);
}

/**
 * An action is found by its name, and is the right one, whatever its name is elsewhere (B13).
 */
static void testFindAction(void) {
    void (*action)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findAction("lookupAction", &action));
    TEST_ASSERT_TRUE(action == lookupAction);
    action();
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findAction("getpgrp", &action));
    action();
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findAction("lookupByHand", &action));
    action();
    TEST_ASSERT_EQUAL_STRING("action mine hand", getLog());
}

/**
 * An evaluation is found by its name, and is the right one.
 */
static void testFindEvaluation(void) {
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findEvaluation("lookupEvaluation", &evaluation));
    TEST_ASSERT_EQUAL_INT(5, evaluation());
}

/**
 * A name leads only to a function of its kind: an action is not an evaluation, nor the other way round (B13).
 */
static void testOtherKind(void) {
    void (*action)(void) = NULL;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, findAction("lookupEvaluation", &action));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_MISSING_FUNCTION, findEvaluation("lookupAction", &evaluation));
}

/**
 * What does not have the symbol is missing: an unknown name, a static function, a function with its plain symbol.
 */
static void testMissing(void) {
    lookupHidden();
    lookupOld();
    assertMissing("lookupUnknown");
    assertMissing("lookupHidden");
    assertMissing("lookupOld");
    assertMissing("");
}

/**
 * The functions and the variables of the libraries that the program uses are missing like any other name, even when the
 * program holds an address of its own for one of them, as when it is not position independent (test_lookup_fixed).
 */
static void testLibraryNames(void) {
    const char* const names[] = {"pause", "exit", "environ", "getppid", "main", "csStart", "dlsym"};
    int (*const volatile taken)(void) = pause;

    TEST_ASSERT_TRUE(taken != NULL);
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        assertMissing(names[i]);
    }
}

/**
 * The functions of the user may be in a shared library.
 */
static void testUserLibrary(void) {
    void (*action)(void) = NULL;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findAction("libraryAction", &action));
    TEST_ASSERT_EQUAL_HEX(CS_ERR_OK, findEvaluation("libraryEvaluation", &evaluation));
    TEST_ASSERT_EQUAL_INT(6, evaluation());
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testFindAction);
    RUN_TEST(testFindEvaluation);
    RUN_TEST(testOtherKind);
    RUN_TEST(testMissing);
    RUN_TEST(testLibraryNames);
    RUN_TEST(testUserLibrary);

    return UNITY_END();
}
