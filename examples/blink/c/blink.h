/*
 * File: blink.h
 * Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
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

#ifndef BLINK_H
#define BLINK_H

#include <corstate/corstate.h>

extern int blink_goal; /* the number of blinks before the light is switched off */

/**
 * Warm up for a tenth of a second.
 */
CS_ACTION(warmUp);

/**
 * Blink once, in two hundredths of a second.
 */
CS_ACTION(blink);

/**
 * Tell how many times the light blinked.
 */
CS_ACTION(switchOff);

/**
 * An evaluation that is always true.
 * @return 1.
 */
CS_EVALUATION(always);

/**
 * Tell whether the light warmed up for long enough.
 * @return Whether it did.
 */
CS_EVALUATION(isWarm);

/**
 * Tell whether the light blinked enough.
 * @return Whether it did.
 */
CS_EVALUATION(blinkedEnough);

#endif /* BLINK_H */
