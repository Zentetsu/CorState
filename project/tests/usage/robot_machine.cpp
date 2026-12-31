/*
 * File: robot_machine.cpp
 * Created Date: Tuesday, December 22nd 2026, 4:09:11 pm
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

#include "usage/robot_machine.hpp"

#include <iostream>
#include <string>

static std::string robot_log;
static bool config_valid = true;

CS_ACTION(readConfig) { robot_log += "read"; }

CS_EVALUATION(validConfig) { return config_valid ? 1 : 0; }

CS_EVALUATION(in) { return 1; }

CS_EVALUATION(out) { return 1; }

CS_ACTION(moveRobot) { robot_log += " move"; }

void forgottenMacro() { std::cout << "never called" << std::endl; }

void cs_action_moveByHand() { robot_log += "hand"; }

int validByHand() { return 1; }

void reset_robot() {
    robot_log.clear();
    config_valid = true;
}

void set_config_valid(int is_valid) { config_valid = is_valid != 0; }

const char* get_robot_log() { return robot_log.c_str(); }
