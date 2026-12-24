"""
File: runLive.py
Created Date: Thursday, December 24th 2026, 10:10:00 am
Author: Zentetsu

----

Last Modified: Thu Dec 24 2026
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

"""The machine of run.py, for a longer time, and its trace saved again and again while it runs."""

import sys
import threading

import blink
from CorState import SMError, StateMachine

over = threading.Event()
saveCount = 0


def saveAgain():
    """Save the trace every tenth of a second, until the run is over. A save that fails is told once, and the next ones are still tried."""
    global saveCount
    isFailureTold = False
    while not over.wait(0.1):
        try:
            machine.saveTrace("blink.trace.jsonl")
            saveCount += 1
        except SMError as error:
            if not isFailureTold:
                print(error, file=sys.stderr)
            isFailureTold = True


machine = StateMachine("blink")
machine.loadJSON("blink.json")
machine.startTrace(10000)
blink.blinkGoal = 500
saver = threading.Thread(target=saveAgain)
saver.start()

try:
    machine.start()
finally:
    over.set()
    saver.join()
    print("saved", saveCount, "times during the run")
    machine.saveTrace("blink.trace.jsonl")
