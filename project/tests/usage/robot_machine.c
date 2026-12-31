/*
 * File: robot_machine.c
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

#include "usage/robot_machine.h"

#include <string.h>

static char robot_log[256];
static int config_valid = 1;

/**
 * Add a word to the log.
 * @param word The word, which starts with a space unless it is always the first.
 */
static void note(const char* word) { strncat(robot_log, word, sizeof(robot_log) - strlen(robot_log) - 1); }

CS_ACTION(readConfig) { note("read"); }

CS_EVALUATION(validConfig) { return config_valid; }

CS_EVALUATION(in) { return 1; }

CS_EVALUATION(out) { return 1; }

CS_ACTION(moveRobot) { note(" move"); }

void forgottenMacro(void) { note(" never"); }

void cs_action_moveByHand(void) { note("hand"); }

int cs_evaluation_validByHand(void) { return 1; }

void reset_robot(void) {
    robot_log[0] = '\0';
    config_valid = 1;
}

void set_config_valid(int is_valid) { config_valid = is_valid; }

const char* get_robot_log(void) { return robot_log; }
