"""
File: run.py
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
the Free Software Foundation, version 3.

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

"""Run the machine of blink.json, and save its trace, even when the run ends with an error."""

from corstate import StateMachine

machine = StateMachine("blink")
machine.load_json("blink.json")
machine.start_trace(10000)

try:
    machine.start()
finally:
    machine.save_trace("blink.trace.jsonl")
