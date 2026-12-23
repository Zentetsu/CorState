/*
 * File: corstate.h
 * Created Date: Thursday, December 26th 2024, 6:19:44 pm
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

/* A program must not disturb a machine from inside one of its own steps, that is from an action, an evaluation or the
 * report handler of this machine. The functions that say "refused from inside a step" do nothing when they are called
 * there: the step goes on as if they had not been called. The refusal is CS_ERR_NESTED_CALL in csGetError. The others may
 * be called there, and all of them may be called on another machine, which is how an action runs a machine of its own.
 *
 * Different machines can be used by different threads at the same time, whatever the functions (B19). One machine is used by
 * one thread at a time, except csStop, which any thread and any signal handler may call at any time, until the machine is
 * freed, and csSaveTrace, which any thread may call while the machine is stepped. The actions and the evaluations run in the thread that steps: those that two machines share must allow it.
 *
 * No function stops the program when it is given NULL. It does nothing, and returns CS_ERR_INVALID_ARGUMENT or
 * CS_STATUS_ERROR, or the value that its comment tells. */

/* ------------------------------------------- */
/* Actions and evaluations named by a file     */
/* ------------------------------------------- */

/* CS_ACTION(name) and CS_EVALUATION(name) declare and define the functions that a machine file names, in the same way in C and
 * in C++:
 *
 *     CS_ACTION(readConfig);                       in a header
 *     CS_EVALUATION(validConfig);
 *
 *     CS_ACTION(readConfig) { puts("reading"); }   in a source
 *     CS_EVALUATION(validConfig) { return 1; }
 *
 * They stand for void readConfig(void) and int validConfig(void), and the program calls these functions by these names. The file
 * names them so too: "action": "readConfig". Only their symbols are different, csAction_readConfig and csEvaluation_validConfig.
 * csLoadJSONFile looks for these symbols (B13), so a name cannot lead to a function of another library, nor to one of the other
 * kind. Two functions of the same kind and of the same name cannot be in one program, even in two sources: the link fails.
 *
 * Each macro is a declaration that gives the symbol, exported even from a program compiled with -fvisibility=hidden, then the
 * start of a second one, which a semicolon or a body completes: a label cannot be given to a definition. */
#define CS_ACTION_PREFIX "csAction_"
#define CS_EVALUATION_PREFIX "csEvaluation_"

#ifdef __APPLE__
#define CS_LABEL(symbol) __asm__("_" symbol)
#else
#define CS_LABEL(symbol) __asm__(symbol)
#endif

#define CS_ACTION(name)                                      \
    void name(void) CS_LABEL(CS_ACTION_PREFIX #name) CS_API; \
    void name(void)

#define CS_EVALUATION(name)                                     \
    int name(void) CS_LABEL(CS_EVALUATION_PREFIX #name) CS_API; \
    int name(void)

/* ------------------------------------------- */
/* Machine                                     */
/* ------------------------------------------- */

/**
 * Create an empty state machine. Machines share nothing, so any number can live in one process (B19).
 * @param name The name of the state machine. It is not copied: it must live as long as the machine. NULL is an empty name.
 * @return The state machine, or NULL without memory.
 */
CS_API StateMachine* csCreateStateMachine(const char* name);

/**
 * Get the name of a state machine.
 * @param sm The state machine.
 * @return The name given to csCreateStateMachine, never NULL: an empty text without name or without machine.
 */
CS_API const char* csGetName(const StateMachine* sm);

/**
 * Free a state machine, with its states and its transitions. Refused from inside a step: nothing is freed, and the pointer
 * is not changed.
 * @param sm The address of the state machine pointer, set to NULL.
 */
CS_API void csFreeStateMachine(StateMachine** sm);

/* ------------------------------------------- */
/* Loading a file                              */
/* ------------------------------------------- */

/**
 * Load a machine from a JSON file and check it, so that it is ready to run. Nothing is ever written (B20). On a refusal
 * the machine is left empty, and csGetError tells why, with every missing name (B13, B14).
 * The actions and the evaluations are the functions that the program writes with CS_ACTION and CS_EVALUATION, found by their
 * symbols with dlsym. They must not be static, and one written without these macros is missing. The program must export its
 * symbols: the CMake target CorState::CorState arranges it, otherwise link the program with -rdynamic.
 * Refused from inside a step.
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
 * @return The ID, or CS_NO_ID for NULL.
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
 * @return 1 for an encapsulating state, 0 otherwise and for NULL.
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
 * Free a state that no machine owns. Nothing is done for a state added to a machine, which frees it itself.
 * @param state The address of the state pointer, set to NULL.
 */
CS_API void csFreeState(State** state);

/**
 * Add a state to a machine, which then owns it. The machine must be checked again before it runs, and a state must not
 * be changed any more once it is checked. Refused from inside a step. The ID is not compared with those of the other states:
 * csCheckStateMachineIntegrity finds the duplicates.
 * @param sm The state machine.
 * @param state The state.
 * @return The error code: CS_ERR_ALREADY_ADDED when a machine already owns the state, this one or another. On any other
 * error, the state still belongs to the caller.
 */
CS_API CsError csAddState(StateMachine* sm, State* state);

/**
 * Remove a state from a machine, and free it. The machine must be checked again before it runs. Refused from inside a step:
 * only csGetError tells it.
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
 * @return The ID, or CS_NO_ID for NULL.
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
 * Get the two ends of a transition. For NULL, nothing is written.
 * @param transition The transition.
 * @param idIn Receives the state it starts at, or NULL when it is not needed.
 * @param idOut Receives the state it goes to, or NULL when it is not needed.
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
 * Free a transition that no machine owns. Nothing is done for a transition added to a machine, which frees it itself.
 * @param transition The address of the transition pointer, set to NULL.
 */
CS_API void csFreeTransition(Transition** transition);

/**
 * Add a transition to a machine, which then owns it. Transitions are tried in the order they are added (B4). The
 * machine must be checked again before it runs, and a transition must not be changed any more once it is checked. Refused
 * from inside a step. The ID is not compared with those of the other transitions: csCheckStateMachineIntegrity finds the
 * duplicates.
 * @param sm The state machine.
 * @param transition The transition.
 * @return The error code: CS_ERR_ALREADY_ADDED when a machine already owns the transition, this one or another. On any other
 * error, the transition still belongs to the caller.
 */
CS_API CsError csAddTransition(StateMachine* sm, Transition* transition);

/**
 * Remove a transition from a machine, and free it. The machine must be checked again before it runs. Refused from inside a
 * step: only csGetError tells it.
 * @param sm The state machine.
 * @param id The ID of the transition.
 */
CS_API void csRemoveTransition(StateMachine* sm, int id);

/**
 * Check a machine built by hand with the rules of a file (B13, B14), and make it ready to run: this is where the memory
 * used by the steps is reserved (B18). csLoadJSONFile already does it. Refused from inside a step.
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
 * gives the same result until the machine is started again.
 * Refused from inside a step, with CS_STATUS_ERROR for the nested call only. The step that is running gives its own result.
 * The actions, the evaluations and the report handler must return: a step left by longjmp or by a C++ exception never
 * ends, and the machine then refuses everything, even to be freed.
 * @param sm The state machine, loaded or checked.
 * @return CS_STATUS_RUNNING, CS_STATUS_FINISHED, or CS_STATUS_ERROR with the detail in csGetError (D1).
 */
CS_API CsStatus csStep(StateMachine* sm);

/**
 * Start a machine from its initial transition, and repeat csStep, without any pause, until the end (B2, B15). Refused from
 * inside a step, with CS_STATUS_ERROR for the nested call only.
 * @param sm The state machine, loaded or checked.
 * @return CS_STATUS_FINISHED, or CS_STATUS_ERROR with the detail in csGetError (D1).
 */
CS_API CsStatus csStart(StateMachine* sm);

/**
 * Put a machine back before its initial transition, whatever happened before, for a caller that uses csStep (B15). The
 * last error is forgotten, but not a stop request that is still waiting (B16). No function is called. Refused from inside a
 * step: only csGetError tells it.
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
 * CS_ERR_NESTED_CALL tells that a call was refused from inside a step: the message names the function, the first one if
 * there were several. It does not stop the machine, so it can be there after CS_STATUS_RUNNING or CS_STATUS_FINISHED, until
 * the machine is started, restarted, checked or loaded again. The error of a step that gives CS_STATUS_ERROR replaces it.
 * @param sm The state machine.
 * @return The detail, never NULL, valid until the next call on this machine. For NULL, CS_ERR_INVALID_ARGUMENT.
 */
CS_API const CsErrorDetail* csGetError(const StateMachine* sm);

/**
 * Set the function that receives what a machine does while it runs (B17). Called from inside a step, it applies from the
 * next report.
 * @param sm The state machine.
 * @param handler The function, or NULL for none.
 * @param userData Passed to the function with each report.
 */
CS_API void csSetReportHandler(StateMachine* sm, CsReportHandler handler, void* userData);

/* ------------------------------------------- */
/* Trace                                       */
/* ------------------------------------------- */

/**
 * Turn on the trace of a machine: from the next step, what each step reports is recorded with its time, beside the report
 * handler (T1, T3). All the memory is taken here, 64 bytes for each event, and none by the steps (T2). Called while a trace is
 * on, it begins a new one. Changing the machine, or loading, empties the trace and leaves it on (T9). Refused from inside a step.
 * @param sm The state machine.
 * @param size The number of events that are kept, 1 at least. The mark of a new run is one event. A step has 2 of them most of the
 * time, and more when it enters several levels. When there is no room left, the oldest steps are lost (T4).
 * @param grouped Whether a step that does the same as the one before it is only counted, as when a state waits (T5), or
 * recorded with its own time (T11).
 * @return The error code. On an error, the trace that was on goes on.
 */
CS_API CsError csStartTrace(StateMachine* sm, int size, bool grouped);

/**
 * Save the steps recorded so far, without the one that is running, and go on recording (T7). It can be called from an action, from
 * the report handler, and from any thread while another one steps the machine, which never waits for it. It must not be called
 * from a signal handler, nor at the same time as a function that changes the machine, checks it, frees it, or turns the trace on
 * or off.
 * The file is written beside the target under another name, then takes its place once complete, with the permissions of a new file.
 * @param sm The state machine.
 * @param path The path of the file, for example robot.trace.jsonl. The one that was there is replaced, at the end of the link if
 * it is one.
 * @return The error code: CS_ERR_NO_TRACE when no trace is on, CS_ERR_FILE_NOT_WRITTEN or CS_ERR_NO_MEMORY. On an error, the file that
 * was there is unchanged. csGetError does not tell it, as another thread may be using it.
 */
CS_API CsError csSaveTrace(const StateMachine* sm, const char* path);

/**
 * Turn off the trace of a machine, and forget what was recorded. Freeing the machine does it too. Refused from inside a step: only
 * csGetError tells it.
 * @param sm The state machine.
 */
CS_API void csStopTrace(StateMachine* sm);

#ifdef __cplusplus
}
#endif

#endif /* CORSTATE_H */
