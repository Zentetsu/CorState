/*
 * File: blink.c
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

#include "blink.h"

#include <stdio.h>
#include <time.h>

int blink_goal = 100;

static int warm = 0;
static int blinks = 0;

/**
 * Wait.
 * @param milliseconds The time to wait, less than a second.
 */
static void pause_for(long milliseconds) {
    struct timespec duration = {0, milliseconds * 1000000L};
    nanosleep(&duration, NULL);
}

CS_ACTION(warmUp) {
    warm++;
    pause_for(100);
}

CS_ACTION(blink) {
    blinks++;
    pause_for(20);
}

CS_ACTION(switchOff) { printf("off after %d blinks\n", blinks); }

CS_EVALUATION(always) { return 1; }

CS_EVALUATION(isWarm) { return warm >= 3; }

CS_EVALUATION(blinkedEnough) { return blinks >= blink_goal; }
