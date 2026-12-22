/*
 * File: robotMachine.cpp
 * Created Date: Tuesday, December 22nd 2026, 4:09:11 pm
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

#include "usage/robotMachine.hpp"

#include <iostream>
#include <string>

static std::string robotLog;
static bool configValid = true;

void readConfig() { robotLog += "read"; }

int validConfig() { return configValid ? 1 : 0; }

int in() { return 1; }

int out() { return 1; }

void moveRobot() { robotLog += " move"; }

void forgottenLabel() { std::cout << "never called" << std::endl; }

void resetRobot() {
    robotLog.clear();
    configValid = true;
}

void setConfigValid(int isValid) { configValid = isValid != 0; }

const char* getRobotLog() { return robotLog.c_str(); }
