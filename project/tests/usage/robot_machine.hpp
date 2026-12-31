/*
 * File: robot_machine.hpp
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

#ifndef ROBOT_MACHINE_HPP
#define ROBOT_MACHINE_HPP

#include <corstate/corstate.h>

/* What starts the symbol of a function written by hand. A label is taken as it is, and on macOS the symbols of C start with an underscore. */
#ifdef __APPLE__
#define HAND_UNDERSCORE "_"
#else
#define HAND_UNDERSCORE ""
#endif

/* The functions named by robot.json, as a C++ program declares them. robot_machine.h is its C twin, where they are written in the same way. */

/**
 * Action of the state read: note that the configuration was read.
 */
CS_ACTION(readConfig);

/**
 * Evaluation of the transition go.
 * @return Whether the configuration is valid, as chosen by set_config_valid.
 */
CS_EVALUATION(validConfig);

/**
 * Evaluation of the initial transition.
 * @return 1, always true.
 */
CS_EVALUATION(in);

/**
 * Evaluation of the final transition.
 * @return 1, always true.
 */
CS_EVALUATION(out);

/* A block extern "C" changes nothing to a function written with a macro. */
extern "C" {

/**
 * Action of the state move: note that the robot moved.
 */
CS_ACTION(moveRobot);
}

/**
 * Action named by robot_old.json that is not written with a macro, so cs_load_json_file does not find it.
 */
void forgottenMacro() asm("forgottenMacro");

/**
 * Action named by robot_hand.json, written by hand under the symbol that cs_load_json_file looks for.
 */
extern "C" void cs_action_moveByHand();

/**
 * Evaluation named by robot_hand.json, written by hand under the symbol that cs_load_json_file looks for.
 * @return 1, always true.
 */
int validByHand() asm(HAND_UNDERSCORE "cs_evaluation_validByHand");

/* What only the tests call needs no macro. */

/**
 * Forget the actions that ran, and make the configuration valid.
 */
void reset_robot();

/**
 * Choose the answer of validConfig.
 * @param is_valid 1 for a valid configuration, 0 for a wrong one.
 */
void set_config_valid(int is_valid);

/**
 * Get the actions that ran.
 * @return One word for each, separated by one space.
 */
const char* get_robot_log();

#endif /* ROBOT_MACHINE_HPP */
