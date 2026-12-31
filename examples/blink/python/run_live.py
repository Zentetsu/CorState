"""
File: run_live.py
Created Date: Thursday, December 24th 2026, 10:10:00 am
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

"""The machine of run.py, for a longer time, and its trace saved again and again while it runs."""

import sys
import threading

import blink
from corstate import SMError, StateMachine

over = threading.Event()
save_count = 0


def save_again():
    """Save the trace every tenth of a second, until the run is over. A save that fails is told once, and the next ones are still tried."""
    global save_count
    is_failure_told = False
    while not over.wait(0.1):
        try:
            machine.save_trace("blink.trace.jsonl")
            save_count += 1
        except SMError as error:
            if not is_failure_told:
                print(error, file=sys.stderr)
            is_failure_told = True


machine = StateMachine("blink")
machine.load_json("blink.json")
machine.start_trace(10000)
blink.blink_goal = 500
saver = threading.Thread(target=save_again)
saver.start()

try:
    machine.start()
finally:
    over.set()
    saver.join()
    print("saved", save_count, "times during the run")
    machine.save_trace("blink.trace.jsonl")
