/*
 * File: relabelled_source.cpp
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

#include "relabelled_source.hpp"

#define OLD_PREFIX "csAction_"

/**
 * Read the configuration, with a label in two parts.
 */
extern "C" void cs_action_readConfig() __asm__(OLD_PREFIX "readConfig");

void cs_action_readConfig() {}

CS_ACTION(initCamera) {}

CS_EVALUATION(in) { return 1; }

CS_EVALUATION(validConfig) { return 1; }

CS_EVALUATION(out) { return 1; }
