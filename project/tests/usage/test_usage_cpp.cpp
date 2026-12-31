/*
 * File: test_usage_cpp.cpp
 * Created Date: Tuesday, December 22nd 2026, 4:12:45 pm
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

#include "unity.h"
#include "usage/robot_machine.hpp"
#include "usage/scenarios.h"

/**
 * A lambda without capture is an evaluation or an action.
 */
static void test_lambda(void) {
    add_robot_state(1, "read", [] { readConfig(); });
    add_robot_transition(0, CS_INITIAL, 1, [] { return 1; });
    add_robot_transition(1, 1, CS_FINAL, [] { return 1; });
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, cs_check_state_machine_integrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, cs_start(sm));
    TEST_ASSERT_EQUAL_STRING("read", get_robot_log());
}

/**
 * Run the scenarios from C++, then what only C++ can do.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    run_scenarios();
    RUN_TEST(test_lambda);

    return UNITY_END();
}
