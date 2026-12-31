/*
 * File: old.h
 * Created Date: Tuesday, December 22nd 2026, 6:10:00 pm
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

#ifndef ANSWER_OLD_H
#define ANSWER_OLD_H

/* STATE DEFINITION */

/**
 * Read the configuration, as programs wrote it before CS_ACTION.
 */
void readConfig(void);

/**
 * Start the camera.
 */
void initCamera(void);

/* TRANSITION DEFINITION */

/**
 * The evaluation of the initial transition.
 * @return 1, always true.
 */
int in(void);

/**
 * Tell whether the configuration is valid.
 * @return 1, always true.
 */
int validConfig(void);  // checked twice

/**
 * The evaluation of the final transition.
 * @return 1, always true.
 */
int out(void);

/**
 * A function that the machine does not name.
 * @param value A value.
 * @return The double.
 */
int helper(int value);

#endif /* ANSWER_OLD_H */
