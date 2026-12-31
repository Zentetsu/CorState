/*
 * File: step_trap.h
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

#ifndef CS_STEP_TRAP_H
#define CS_STEP_TRAP_H

/* What was seen while a function ran in the trap. */
typedef enum {
    TRAP_NOTHING,    /* it asked nothing from the system */
    TRAP_MEMORY,     /* it took or gave back memory, itself or through the C library */
    TRAP_SYSTEM,     /* it made a system call: opening a file, printing, taking memory in another way... */
    TRAP_UNAVAILABLE /* the trap could not be set, so nothing is known */
} cs_trap_result_t;

/**
 * Run a function in a child process where the memory functions are counted, and where any system call ends the process. So
 * nothing can escape, whether it comes from the library or from the C library.
 * @param run The function.
 * @return What was seen first.
 */
cs_trap_result_t cs_step_trap_run(void (*run)(void));

#endif /* CS_STEP_TRAP_H */
