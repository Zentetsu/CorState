/*
 * File: corstate.h
 * Created Date: Thursday, December 26th 2024, 6:19:44 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Tue Dec 22 2026
 * Modified By: Zentetsu
 *
 * ----
 *
 * Project: CorState
 * Copyright (c) 2024 Zentetsu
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

#ifndef CORSTATE_H
#define CORSTATE_H

#define CS_API __attribute__((visibility("default")))

#include <stdbool.h>

#include "corstate/error.h"
#include "corstate/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------- */
/* Machine                                     */
/* ------------------------------------------- */

/**
 * Create an empty state machine. Machines share nothing, so any number can live in one process (B19).
 * @param name The name of the state machine. It is not copied: it must live as long as the machine.
 * @return The state machine, or NULL without memory.
 */
CS_API StateMachine* csCreateStateMachine(const char* name);

/**
 * Get the name of a state machine.
 * @param sm The state machine.
 * @return The name given to csCreateStateMachine.
 */
CS_API const char* csGetName(const StateMachine* sm);

/**
 * Free a state machine, with its states and its transitions.
 * @param sm The address of the state machine pointer, set to NULL.
 */
CS_API void csFreeStateMachine(StateMachine** sm);

/* ------------------------------------------- */
/* Loading a file                              */
/* ------------------------------------------- */

/**
 * Load a machine from a JSON file and check it, so that it is ready to run. Nothing is ever written (B20). On a refusal
 * the machine is left empty, and csGetError tells why, with every missing name (B13, B14).
 * The actions and the evaluations are the functions that the program declares for its state machine, `void name(void)` and
 * `int name(void)`, found by their names with dlsym. They must not be static. In C++, each needs its plain name: declare it
 * extern "C", or with a label, `void name() asm("name");`. The program must export its symbols: the CMake target
 * CorState::CorState arranges it, otherwise link the program with -rdynamic.
 * @param sm The state machine, still empty.
 * @param filename The path to the JSON file.
 * @param strict Whether the machine must have exactly one final transition (D3).
 * @return The error code.
 */
CS_API CsError csLoadJSONFile(StateMachine* sm, const char* filename, bool strict);

/* ------------------------------------------- */
/* Building a machine by hand                  */
/* ------------------------------------------- */

/**
 * Create a state, without action, at the top level and not encapsulating.
 * @param id The ID of the state, from 0 to CS_MAX_ID.
 * @return The state, or NULL without memory.
 */
CS_API State* csCreateState(int id);

/**
 * Get the ID of a state.
 * @param state The state.
 * @return The ID.
 */
CS_API int csGetStID(const State* state);

/**
 * Set the name of a state, used by the error messages (D1).
 * @param state The state.
 * @param name The name. It is not copied: it must live as long as the state.
 */
CS_API void csSetStName(State* state, const char* name);

/**
 * Set the action of a state, run each time the state is entered (B3).
 * @param state The state.
 * @param fct The action.
 */
CS_API void csSetStAction(State* state, void (*fct)(void));

/**
 * Set whether a state contains an inner machine.
 * @param state The state.
 * @param encapsulatedModule 1 for an encapsulating state, 0 otherwise.
 */
CS_API void csSetStEncapsulatedModule(State* state, char encapsulatedModule);

/**
 * Get whether a state contains an inner machine.
 * @param state The state.
 * @return 1 for an encapsulating state, 0 otherwise.
 */
CS_API char csGetStEncapsulatedModule(const State* state);

/**
 * Set the state that directly contains a state (B11). When no state of a machine has a parent, the parents are worked
 * out from the transitions, as for a file without parent keys.
 * @param state The state.
 * @param parentId The ID of the containing state, or CS_NO_ID at the top level.
 */
CS_API void csSetStParent(State* state, int parentId);

/**
 * Free a state that no machine owns.
 * @param state The address of the state pointer, set to NULL.
 */
CS_API void csFreeState(State** state);

/**
 * Add a state to a machine, which then owns it. The machine must be checked again before it runs, and a state must not
 * be changed any more once it is checked.
 * @param sm The state machine.
 * @param state The state.
 * @return The error code. On an error, the state still belongs to the caller.
 */
CS_API CsError csAddState(StateMachine* sm, State* state);

/**
 * Remove a state from a machine, and free it. The machine must be checked again before it runs.
 * @param sm The state machine.
 * @param id The ID of the state.
 */
CS_API void csRemoveState(StateMachine* sm, int id);

/**
 * Create a transition, normal and without ends nor evaluation.
 * @param id The ID of the transition, from 0 to CS_MAX_ID.
 * @return The transition, or NULL without memory.
 */
CS_API Transition* csCreateTransition(int id);

/**
 * Get the ID of a transition.
 * @param transition The transition.
 * @return The ID.
 */
CS_API int csGetTrID(const Transition* transition);

/**
 * Set the two ends of a transition. The opposite of the ID of an encapsulating state means its entry as a start, and
 * its exit as a finish.
 * @param transition The transition.
 * @param idIn The state it starts at, or CS_INITIAL.
 * @param idOut The state it goes to, or CS_FINAL.
 */
CS_API void csSetTrInOutID(Transition* transition, int idIn, int idOut);

/**
 * Get the two ends of a transition.
 * @param transition The transition.
 * @param idIn The state it starts at.
 * @param idOut The state it goes to.
 */
CS_API void csGetTrInOutID(const Transition* transition, int* idIn, int* idOut);

/**
 * Set whether a transition interrupts the encapsulating state it starts at, or waits for the end of its inner machine
 * (D2).
 * @param transition The transition.
 * @param interrupt Whether it is an interrupt.
 */
CS_API void csSetTrInterrupt(Transition* transition, bool interrupt);

/**
 * Set the evaluation of a transition. Any result other than 0 is true (B6).
 * @param transition The transition.
 * @param evaluation The evaluation.
 */
CS_API void csSetEvaluation(Transition* transition, int (*evaluation)(void));

/**
 * Free a transition that no machine owns.
 * @param transition The address of the transition pointer, set to NULL.
 */
CS_API void csFreeTransition(Transition** transition);

/**
 * Add a transition to a machine, which then owns it. Transitions are tried in the order they are added (B4). The
 * machine must be checked again before it runs, and a transition must not be changed any more once it is checked.
 * @param sm The state machine.
 * @param transition The transition.
 * @return The error code. On an error, the transition still belongs to the caller.
 */
CS_API CsError csAddTransition(StateMachine* sm, Transition* transition);

/**
 * Remove a transition from a machine, and free it. The machine must be checked again before it runs.
 * @param sm The state machine.
 * @param id The ID of the transition.
 */
CS_API void csRemoveTransition(StateMachine* sm, int id);

/**
 * Check a machine built by hand with the rules of a file (B13, B14), and make it ready to run: this is where the memory
 * used by the steps is reserved (B18). csLoadJSONFile already does it.
 * @param sm The state machine.
 * @param strict Whether the machine must have exactly one final transition (D3).
 * @return The error code; csGetError gives the detail.
 */
CS_API CsError csCheckStateMachineIntegrity(StateMachine* sm, bool strict);

/* ------------------------------------------- */
/* Running                                     */
/* ------------------------------------------- */

/**
 * Run one step: take at most one transition, and run the action of the state it reaches (B1). A step never waits,
 * allocates no memory, opens no file and prints nothing (B2, B18). After the end or an error, it calls nothing and
 * gives the same result until the machine is started again. It must not be called from an action or an evaluation of
 * the same machine.
 * @param sm The state machine, loaded or checked.
 * @return CS_STATUS_RUNNING, CS_STATUS_FINISHED, or CS_STATUS_ERROR with the detail in csGetError (D1).
 */
CS_API CsStatus csStep(StateMachine* sm);

/**
 * Start a machine from its initial transition, and repeat csStep, without any pause, until the end (B2, B15).
 * @param sm The state machine, loaded or checked.
 * @return CS_STATUS_FINISHED, or CS_STATUS_ERROR with the detail in csGetError (D1).
 */
CS_API CsStatus csStart(StateMachine* sm);

/**
 * Put a machine back before its initial transition, whatever happened before, for a caller that uses csStep (B15). The
 * last error is forgotten, but not a stop request that is still waiting (B16). No function is called.
 * @param sm The state machine.
 */
CS_API void csRestart(StateMachine* sm);

/**
 * Request the end of a machine, from any thread or from a signal handler (B16). The function that is running finishes,
 * nothing more is called, and the step gives CS_STATUS_FINISHED, as does csStart. A request is never lost: made while no
 * step is running, it is taken by the next one, before anything is called. Made before the machine is started, or after
 * it ended, it ends the next start at once; the start after that one runs normally.
 * @param sm The state machine.
 */
CS_API void csStop(StateMachine* sm);

/**
 * Get the last error of a machine, from loading, checking or running it.
 * @param sm The state machine.
 * @return The detail, never NULL, valid until the next call on this machine.
 */
CS_API const CsErrorDetail* csGetError(const StateMachine* sm);

/**
 * Set the function that receives what a machine does while it runs (B17).
 * @param sm The state machine.
 * @param handler The function, or NULL for none.
 * @param userData Passed to the function with each report.
 */
CS_API void csSetReportHandler(StateMachine* sm, CsReportHandler handler, void* userData);

#ifdef __cplusplus
}
#endif

#endif /* CORSTATE_H */
