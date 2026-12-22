/*
 * File: robotMachine.hpp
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

#ifndef ROBOT_MACHINE_HPP
#define ROBOT_MACHINE_HPP

/* The functions named by robot.json, as a C++ program declares them. robotMachine.h is its C twin. The label gives each its plain name, the one
 * dlsym looks for. */

/**
 * Action of the state read: note that the configuration was read.
 */
void readConfig() asm("readConfig");

/**
 * Evaluation of the transition go.
 * @return Whether the configuration is valid, as chosen by setConfigValid.
 */
int validConfig() asm("validConfig");

/**
 * Evaluation of the initial transition.
 * @return 1, always true.
 */
int in() asm("in");

/**
 * Evaluation of the final transition.
 * @return 1, always true.
 */
int out() asm("out");

/* The other way to get a plain name. */
extern "C" {

/**
 * Action of the state move: note that the robot moved.
 */
void moveRobot();
}

/**
 * Action named by robot_mangled.json that keeps its C++ name, so that dlsym does not find it.
 */
void forgottenLabel();

/* What the tests call directly needs no plain name. */

/**
 * Forget the actions that ran, and make the configuration valid.
 */
void resetRobot();

/**
 * Choose the answer of validConfig.
 * @param isValid 1 for a valid configuration, 0 for a wrong one.
 */
void setConfigValid(int isValid);

/**
 * Get the actions that ran.
 * @return One word for each, separated by one space.
 */
const char* getRobotLog();

#endif /* ROBOT_MACHINE_HPP */
