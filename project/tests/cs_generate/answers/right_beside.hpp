/*
 * File: right_beside.hpp
 * Created Date: Saturday, January 2nd 2027, 11:00:00 am
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Sat Jan 02 2027
 * Modified By: Zentetsu
 *
 * ----
 *
 * Project: CorState
 * Copyright (c) 2027 Zentetsu
 *
 * ----
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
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

#ifndef ANSWER_RIGHT_BESIDE_HPP
#define ANSWER_RIGHT_BESIDE_HPP

#include <corstate/corstate.h>

/**
 * Read the configuration as version 1 did, for the function below.
 */
extern "C" void cs_action_readConfig() __asm__("csAction_readConfig");

/**
 * Read the configuration.
 */
CS_ACTION(readConfig);

/**
 * Start the camera.
 */
CS_ACTION(initCamera);

/**
 * The evaluation of the initial transition.
 * @return 1, always true.
 */
CS_EVALUATION(in);

/**
 * Tell whether the configuration is valid.
 * @return 1, always true.
 */
CS_EVALUATION(validConfig);

/**
 * The evaluation of the final transition.
 * @return 1, always true.
 */
CS_EVALUATION(out);

#endif /* ANSWER_RIGHT_BESIDE_HPP */
