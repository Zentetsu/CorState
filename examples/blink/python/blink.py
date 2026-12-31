"""
File: blink.py
Created Date: Wednesday, December 23rd 2026, 10:20:00 pm
Author: Zentetsu

----

Last Modified: Thu Dec 31 2026
Modified By: Zentetsu

----

Project: CorState
Copyright (c) 2026 Zentetsu

----

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.

----

HISTORY:
Date      	By	Comments
----------	---	---------------------------------------------------------
"""  # noqa

"""The functions that blink.json names."""

import time

blink_goal = 100
warm = 0
blinks = 0


def warmUp():
    """Warm up for a tenth of a second."""
    global warm
    warm += 1
    time.sleep(0.1)


def blink():
    """Blink once, in two hundredths of a second."""
    global blinks
    blinks += 1
    time.sleep(0.02)


def switchOff():
    """Tell how many times the light blinked."""
    print("off after", blinks, "blinks")


def always():
    """Give an evaluation that is always true.

    Returns:
        bool: True

    """
    return True


def isWarm():
    """Tell whether the light warmed up for long enough.

    Returns:
        bool: whether it did

    """
    return warm >= 3


def blinkedEnough():
    """Tell whether the light blinked enough.

    Returns:
        bool: whether it did

    """
    return blinks >= blink_goal
