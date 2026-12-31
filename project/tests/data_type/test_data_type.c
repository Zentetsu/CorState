/*
 * File: test_data_type.c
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

#include "container/data_type.h"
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
 * Only CS_DATA_TYPE_INT_INFINITY stands for "inf" at the start of a transition.
 */
static void test_isinf_int(void) {
    TEST_ASSERT_EQUAL_INT(1, cs_data_type_isinf_int(CS_DATA_TYPE_INT_INFINITY));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_isinf_int(-CS_DATA_TYPE_INT_INFINITY));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_isinf_int(CS_DATA_TYPE_INT_INFINITY - 1));
}

/**
 * Each type has its comparison, and the other types have none.
 */
static void test_eq_test(void) {
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_INT) == cs_data_type_eq_int);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_FLOAT) == cs_data_type_eq_float);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_DOUBLE) == cs_data_type_eq_double);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_STRING) == cs_data_type_eq_string);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_CHAR) == cs_data_type_eq_char);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_T_LIST) == NULL);
    TEST_ASSERT_TRUE(cs_data_type_eq_test(CS_DATA_TYPE_NO_TYPE) == NULL);
}

/**
 * Integers are compared whole: 0 and 256 have the same first byte.
 */
static void test_eq_int(void) {
    int zero = 0;
    int other = 256;
    int same = 256;

    TEST_ASSERT_EQUAL_INT(0, cs_data_type_eq_int(&zero, &other));
    TEST_ASSERT_EQUAL_INT(1, cs_data_type_eq_int(&other, &same));
}

/**
 * Floats, doubles, strings and characters are compared by their value, not by their address.
 */
static void test_eq_other_types(void) {
    float floats[] = {1.5F, 1.5F, 2.5F};
    double doubles[] = {1.5, 1.5, 2.5};
    char words[][6] = {"Hello", "Hello", "World"};

    TEST_ASSERT_EQUAL_INT(1, cs_data_type_eq_float(&floats[0], &floats[1]));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_eq_float(&floats[0], &floats[2]));
    TEST_ASSERT_EQUAL_INT(1, cs_data_type_eq_double(&doubles[0], &doubles[1]));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_eq_double(&doubles[0], &doubles[2]));
    TEST_ASSERT_EQUAL_INT(1, cs_data_type_eq_string(words[0], words[1]));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_eq_string(words[0], words[2]));
    TEST_ASSERT_EQUAL_INT(1, cs_data_type_eq_char(&words[0][0], &words[1][0]));
    TEST_ASSERT_EQUAL_INT(0, cs_data_type_eq_char(&words[0][0], &words[2][0]));
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_isinf_int);
    RUN_TEST(test_eq_test);
    RUN_TEST(test_eq_int);
    RUN_TEST(test_eq_other_types);

    return UNITY_END();
}
