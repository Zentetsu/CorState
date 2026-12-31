/*
 * File: test_transition.c
 * Created Date: Tuesday, December 22nd 2026, 3:38:23 pm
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

#include "machine/transition.h"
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
 * Give an evaluation result other than 0 and 1.
 * @return 2.
 */
static int inner_evaluation(void) { return 2; }

/**
 * A new transition has its ID and nothing else.
 */
static void test_create_transition_instance(void) {
    cs_transition_t* tr = cs_create_transition(7);

    TEST_ASSERT_NOT_NULL(tr);
    TEST_ASSERT_EQUAL_INT(7, cs_get_tr_id(tr));
    TEST_ASSERT_NULL(tr->evaluation);
    TEST_ASSERT_FALSE(tr->interrupt);

    cs_free_transition(&tr);

    TEST_ASSERT_NULL(tr);
}

/**
 * Each setter reaches its field.
 */
static void test_set_transition(void) {
    cs_transition_t* tr = cs_create_transition(1);
    int id_in = 0;
    int id_out = 0;

    cs_set_tr_in_out_id(tr, CS_INITIAL, CS_FINAL);
    cs_set_tr_interrupt(tr, true);
    cs_get_tr_in_out_id(tr, &id_in, &id_out);

    TEST_ASSERT_EQUAL_INT(CS_INITIAL, id_in);
    TEST_ASSERT_EQUAL_INT(CS_FINAL, id_out);
    TEST_ASSERT_TRUE(tr->interrupt);

    cs_free_transition(&tr);
}

/**
 * The result of the evaluation is given as it is, and is 0 without evaluation.
 */
static void test_evaluate(void) {
    cs_transition_t* tr = cs_create_transition(1);

    TEST_ASSERT_EQUAL_INT(0, cs_transition_evaluate(tr));

    cs_set_evaluation(tr, inner_evaluation);
    TEST_ASSERT_EQUAL_INT(2, cs_transition_evaluate(tr));

    cs_free_transition(&tr);
}

/**
 * Run the tests of this module.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_create_transition_instance);
    RUN_TEST(test_set_transition);
    RUN_TEST(test_evaluate);

    return UNITY_END();
}
