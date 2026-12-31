/*
 * File: error.h
 * Created Date: Tuesday, December 22nd 2026, 3:35:20 pm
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

#ifndef CS_ERROR_H
#define CS_ERROR_H

/* ------------------------------------------- */
/* Return type                                 */
/* ------------------------------------------- */
typedef int cs_err_t;
#define CS_ERR_OK 0x0

/* ------------------------------------------- */
/* Category 1 - Use of the library             */
/* ------------------------------------------- */
#define CS_ERR_INVALID_ARGUMENT 0x101 /* a pointer that must be given is NULL */
#define CS_ERR_NO_MEMORY 0x102
#define CS_ERR_NOT_CHECKED 0x103   /* run before cs_load_json_file or cs_check_state_machine_integrity accepted the machine */
#define CS_ERR_NOT_EMPTY 0x104     /* a file is loaded into a machine that already has states or transitions */
#define CS_ERR_NESTED_CALL 0x105   /* called from an action, an evaluation or the report handler of the same machine */
#define CS_ERR_ALREADY_ADDED 0x106 /* the state or the transition already belongs to a machine */
#define CS_ERR_NO_TRACE 0x107      /* T7: a trace is saved, but none is on */

/* ------------------------------------------- */
/* Category 2 - File                           */
/* ------------------------------------------- */
#define CS_ERR_FILE_NOT_READ 0x200    /* missing, or not readable */
#define CS_ERR_INVALID_JSON 0x201     /* the text is not strict JSON in UTF-8, holds a NUL character, or is nested too deep */
#define CS_ERR_INVALID_FORMAT 0x202   /* the JSON is not a CorState machine: key missing, twice, or with a wrong value */
#define CS_ERR_MISSING_FUNCTION 0x203 /* B13: every missing name is in the message */
#define CS_ERR_FILE_NOT_WRITTEN 0x204 /* T7: the file of a trace; the one that was there is unchanged */

/* ------------------------------------------- */
/* Category 3 - Definition of the machine      */
/* ------------------------------------------- */
#define CS_ERR_INVALID_ID 0x300           /* B14: not a whole number from 0 to CS_MAX_ID */
#define CS_ERR_DUPLICATE_STATE 0x301      /* B14: two states share an ID */
#define CS_ERR_DUPLICATE_TRANSITION 0x302 /* B14: two transitions share an ID */
#define CS_ERR_UNKNOWN_STATE 0x303        /* B14: a transition from or to a state that does not exist */
#define CS_ERR_INITIAL_TRANSITION 0x304   /* B14: not exactly one initial transition, or it goes to an exit */
#define CS_ERR_FINAL_TRANSITION 0x305     /* D3: not exactly one final transition, with strict */
#define CS_ERR_ENCAPSULATION_ZERO 0x306   /* B14: an encapsulating state of ID 0 */
#define CS_ERR_INVALID_INTERRUPT 0x307    /* B14: interrupt on a transition that leaves no encapsulating state */
#define CS_ERR_NOT_ENCAPSULATING 0x308    /* B14: -X, as a start or a finish, where X is not encapsulating */
#define CS_ERR_INVALID_EXIT 0x309         /* B14: a transition to -X from outside X */
#define CS_ERR_INVALID_PARENT 0x30A       /* B14: the parents contradict the encapsulation, or name no state */
#define CS_ERR_PARENT_LOOP 0x30B          /* B14: a state contains itself */
#define CS_ERR_AMBIGUOUS_PARENT 0x30C     /* File format: no parent given, and a state is reached at two levels */

/* ------------------------------------------- */
/* Category 4 - Running                        */
/* ------------------------------------------- */
#define CS_ERR_BLOCKED 0x400 /* D1: no transition is possible */

#endif /* CS_ERROR_H */
