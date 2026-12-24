/*
 * File: noPause.h
 * Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Wed Dec 23 2026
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

#ifndef NO_PAUSE_H
#define NO_PAUSE_H

/* Included by the compiler before each source of an example (-include), so that a test does not wait. The example itself does not
 * know it. */

#include <time.h>

/**
 * Take the place of nanosleep.
 * @param duration The time asked for.
 * @param left Not used.
 * @return 0, at once.
 */
static inline int skipPause(const struct timespec* duration, struct timespec* left) {
    (void)duration;
    (void)left;

    return 0;
}

#define nanosleep skipPause

#endif /* NO_PAUSE_H */
