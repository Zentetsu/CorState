/*
 * File: robot_machine.h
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

#ifndef ROBOT_MACHINE_H
#define ROBOT_MACHINE_H

#include <corstate/corstate.h>

/* The functions named by robot.json, as a C program declares them. robot_machine.hpp is its C++ twin. */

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

/**
 * Action of the state move: note that the robot moved.
 */
CS_ACTION(moveRobot);

/**
 * Action named by robot_old.json that is not written with a macro, so cs_load_json_file does not find it.
 */
void forgottenMacro(void);

/**
 * Action named by robot_hand.json, written by hand under the symbol that cs_load_json_file looks for.
 */
void cs_action_moveByHand(void);

/**
 * Evaluation named by robot_hand.json, written by hand under the symbol that cs_load_json_file looks for.
 * @return 1, always true.
 */
int cs_evaluation_validByHand(void);

/**
 * Forget the actions that ran, and make the configuration valid.
 */
void reset_robot(void);

/**
 * Choose the answer of validConfig.
 * @param is_valid 1 for a valid configuration, 0 for a wrong one.
 */
void set_config_valid(int is_valid);

/**
 * Get the actions that ran.
 * @return One word for each, separated by one space.
 */
const char* get_robot_log(void);

#endif /* ROBOT_MACHINE_H */
