/*
 * File: test_usage_cpp.cpp
 * Created Date: Tuesday, December 22nd 2026, 4:12:45 pm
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

#include "unity.h"
#include "usage/robotMachine.hpp"
#include "usage/scenarios.h"

/**
 * A function that keeps its C++ name is not found, and the message says what to do (B13).
 */
static void testMangledName(void) {
    TEST_ASSERT_EQUAL_INT(CS_ERR_MISSING_FUNCTION, csLoadJSONFile(sm, CS_TEST_DATA_DIR "/robot_mangled.json", false));
    TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, "extern \"C\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(csGetError(sm)->m_message, "asm label") != nullptr);
}

/**
 * A lambda without capture is an evaluation or an action.
 */
static void testLambda(void) {
    addRobotState(1, "read", [] { readConfig(); });
    addRobotTransition(0, CS_INITIAL, 1, [] { return 1; });
    addRobotTransition(1, 1, CS_FINAL, [] { return 1; });
    TEST_ASSERT_EQUAL_INT(CS_ERR_OK, csCheckStateMachineIntegrity(sm, true));
    TEST_ASSERT_EQUAL_INT(CS_STATUS_FINISHED, csStart(sm));
    TEST_ASSERT_EQUAL_STRING("read", getRobotLog());
}

/**
 * Run the scenarios from C++, then what only C++ can do.
 * @return The number of failed tests.
 */
int main(void) {
    UNITY_BEGIN();

    runScenarios();
    RUN_TEST(testMangledName);
    RUN_TEST(testLambda);

    return UNITY_END();
}
