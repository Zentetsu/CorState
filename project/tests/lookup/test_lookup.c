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

#include "loader/lookup.h"
#include "support/support.h"
#include "unity.h"

/**
 * Forget the calls before each test.
 */
void setUp(void) { clearLog(); }

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * An action declared by the program.
 */
void lookupAction(void) { addToLog("action"); }

/**
 * An evaluation declared by the program.
 * @return 5.
 */
int lookupEvaluation(void) { return 5; }

/**
 * An action that cannot be found, because it is static.
 */
static void lookupHidden(void) { addToLog("hidden"); }

/**
 * An action of the program is found by its name, and is the right one.
 */
static void testFindAction(void) {
    void (*action)(void) = NULL;

    TEST_ASSERT_TRUE(findAction("lookupAction", &action));
    action();
    TEST_ASSERT_EQUAL_STRING("action", getLog());
}

/**
 * An evaluation of the program is found by its name, and is the right one.
 */
static void testFindEvaluation(void) {
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_TRUE(findEvaluation("lookupEvaluation", &evaluation));
    TEST_ASSERT_EQUAL_INT(5, evaluation());
}

/**
 * A name that does not exist is not found, and the address does not change.
 */
static void testUnknownName(void) {
    void (*action)(void) = lookupHidden;
    int (*evaluation)(void) = NULL;

    TEST_ASSERT_FALSE(findAction("lookupUnknown", &action));
    TEST_ASSERT_TRUE(action == lookupHidden);
    TEST_ASSERT_FALSE(findEvaluation("lookupUnknown", &evaluation));
    TEST_ASSERT_TRUE(evaluation == NULL);
}

/**
 * A static function is not found: the known limit of dlsym.
 */
static void testStaticFunction(void) {
    void (*action)(void) = NULL;

    lookupHidden();
    TEST_ASSERT_FALSE(findAction("lookupHidden", &action));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testFindAction);
    RUN_TEST(testFindEvaluation);
    RUN_TEST(testUnknownName);
    RUN_TEST(testStaticFunction);

    return UNITY_END();
}
