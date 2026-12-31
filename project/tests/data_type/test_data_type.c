/*
 * File: test_dataType.c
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

#include "container/dataType.h"
#include "unity.h"

/**
 * Nothing to prepare before a test.
 */
void setUp(void) {}

/**
 * Nothing to clean after a test.
 */
void tearDown(void) {}

/**
 * Only INT_INFINITY stands for "inf" at the start of a transition.
 */
static void testIsinfInt(void) {
    TEST_ASSERT_EQUAL_INT(1, isinfInt(INT_INFINITY));
    TEST_ASSERT_EQUAL_INT(0, isinfInt(-INT_INFINITY));
    TEST_ASSERT_EQUAL_INT(0, isinfInt(INT_INFINITY - 1));
}

/**
 * Each type has its comparison, and the other types have none.
 */
static void testEqTest(void) {
    TEST_ASSERT_TRUE(eqTest(T_INT) == eqInt);
    TEST_ASSERT_TRUE(eqTest(T_FLOAT) == eqFloat);
    TEST_ASSERT_TRUE(eqTest(T_DOUBLE) == eqDouble);
    TEST_ASSERT_TRUE(eqTest(T_STRING) == eqString);
    TEST_ASSERT_TRUE(eqTest(T_CHAR) == eqChar);
    TEST_ASSERT_TRUE(eqTest(T_LIST) == NULL);
    TEST_ASSERT_TRUE(eqTest(NO_TYPE) == NULL);
}

/**
 * Integers are compared whole: 0 and 256 have the same first byte.
 */
static void testEqInt(void) {
    int zero = 0;
    int other = 256;
    int same = 256;

    TEST_ASSERT_EQUAL_INT(0, eqInt(&zero, &other));
    TEST_ASSERT_EQUAL_INT(1, eqInt(&other, &same));
}

/**
 * Floats, doubles, strings and characters are compared by their value, not by their address.
 */
static void testEqOtherTypes(void) {
    float floats[] = {1.5F, 1.5F, 2.5F};
    double doubles[] = {1.5, 1.5, 2.5};
    char words[][6] = {"Hello", "Hello", "World"};

    TEST_ASSERT_EQUAL_INT(1, eqFloat(&floats[0], &floats[1]));
    TEST_ASSERT_EQUAL_INT(0, eqFloat(&floats[0], &floats[2]));
    TEST_ASSERT_EQUAL_INT(1, eqDouble(&doubles[0], &doubles[1]));
    TEST_ASSERT_EQUAL_INT(0, eqDouble(&doubles[0], &doubles[2]));
    TEST_ASSERT_EQUAL_INT(1, eqString(words[0], words[1]));
    TEST_ASSERT_EQUAL_INT(0, eqString(words[0], words[2]));
    TEST_ASSERT_EQUAL_INT(1, eqChar(&words[0][0], &words[1][0]));
    TEST_ASSERT_EQUAL_INT(0, eqChar(&words[0][0], &words[2][0]));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(testIsinfInt);
    RUN_TEST(testEqTest);
    RUN_TEST(testEqInt);
    RUN_TEST(testEqOtherTypes);

    return UNITY_END();
}
