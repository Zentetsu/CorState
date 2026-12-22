/*
 * File: robotMachine.c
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

#include "usage/robotMachine.h"

#include <string.h>

static char robotLog[256];
static int configValid = 1;

/**
 * Add a word to the log.
 * @param word The word, which starts with a space unless it is always the first.
 */
static void note(const char* word) { strncat(robotLog, word, sizeof(robotLog) - strlen(robotLog) - 1); }

CS_ACTION(readConfig) { note("read"); }

CS_EVALUATION(validConfig) { return configValid; }

CS_EVALUATION(in) { return 1; }

CS_EVALUATION(out) { return 1; }

CS_ACTION(moveRobot) { note(" move"); }

void forgottenMacro(void) { note(" never"); }

void csAction_moveByHand(void) { note("hand"); }

int csEvaluation_validByHand(void) { return 1; }

void resetRobot(void) {
    robotLog[0] = '\0';
    configValid = 1;
}

void setConfigValid(int isValid) { configValid = isValid; }

const char* getRobotLog(void) { return robotLog; }
