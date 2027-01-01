# Changing a program to the new names

This document is for two kinds of programs, in C, in C++ or in Python:

- A program written for a published version, the C library 1.0 or the Python package 0.1: read [From the 1.x version](#from-the-1x-version). The
  names that it must use are there too.
- A program written for version 2 while it was in development, with names such as `csLoadJSONFile` in C or `loadJSON` in the new Python package: read what
  follows.

Before its first release, version 2 took the naming of SharedMemory v2: `snake_case` for the functions of the C library, and the names of PEP 8 for the
[Python package](#python). Only names changed: a function does what it did, with the same arguments, the same results and the same error codes. The
machine files and the trace files are the same.

To move a program in C or in C++, replace the names of the tables below, whole words only, then compile it. The compiler finds what was
forgotten, except the text of a label: see the symbols.

## Functions

| Old name | New name |
|---|---|
| `csCreateStateMachine` | `cs_create_state_machine` |
| `csGetName` | `cs_get_name` |
| `csFreeStateMachine` | `cs_free_state_machine` |
| `csLoadJSONFile` | `cs_load_json_file` |
| `csCreateState` | `cs_create_state` |
| `csGetStID` | `cs_get_st_id` |
| `csSetStName` | `cs_set_st_name` |
| `csSetStAction` | `cs_set_st_action` |
| `csSetStEncapsulatedModule` | `cs_set_st_encapsulated_module` |
| `csGetStEncapsulatedModule` | `cs_get_st_encapsulated_module` |
| `csSetStParent` | `cs_set_st_parent` |
| `csFreeState` | `cs_free_state` |
| `csAddState` | `cs_add_state` |
| `csRemoveState` | `cs_remove_state` |
| `csCreateTransition` | `cs_create_transition` |
| `csGetTrID` | `cs_get_tr_id` |
| `csSetTrInOutID` | `cs_set_tr_in_out_id` |
| `csGetTrInOutID` | `cs_get_tr_in_out_id` |
| `csSetTrInterrupt` | `cs_set_tr_interrupt` |
| `csSetEvaluation` | `cs_set_evaluation` |
| `csFreeTransition` | `cs_free_transition` |
| `csAddTransition` | `cs_add_transition` |
| `csRemoveTransition` | `cs_remove_transition` |
| `csCheckStateMachineIntegrity` | `cs_check_state_machine_integrity` |
| `csStep` | `cs_step` |
| `csStart` | `cs_start` |
| `csRestart` | `cs_restart` |
| `csStop` | `cs_stop` |
| `csGetError` | `cs_get_error` |
| `csSetReportHandler` | `cs_set_report_handler` |
| `csStartTrace` | `cs_start_trace` |
| `csSaveTrace` | `cs_save_trace` |
| `csStopTrace` | `cs_stop_trace` |

## Types

| Old name | New name |
|---|---|
| `StateMachine` | `cs_state_machine_t` |
| `State` | `cs_state_t` |
| `Transition` | `cs_transition_t` |
| `CsError` | `cs_err_t` |
| `CsStatus` | `cs_status_t` |
| `CsErrorDetail` | `cs_error_detail_t` |
| `CsEventType` | `cs_event_type_t` |
| `CsEvent` | `cs_event_t` |
| `CsReportHandler` | `cs_report_handler_t` |

The structures and enumerations that had a tag no longer have one: write `cs_event_t`, not `struct CsEvent`.

The fields lost their prefix `m_` and are in lower case with underscores:

| Type | Old fields | New fields |
|---|---|---|
| `cs_error_detail_t` | `m_code`, `m_stateId`, `m_message` | `code`, `state_id`, `message` |
| `cs_event_t` | `m_type`, `m_transitionId`, `m_stateId` | `type`, `transition_id`, `state_id` |

The macros and the values of the enumerations (`CS_ERR_OK`, `CS_STATUS_RUNNING`, `CS_INITIAL`, ...) did not change.

## The command and the symbols

| | Old name | New name |
|---|---|---|
| Command that creates the missing functions | `generateStateMachine` | `cs_generate` |
| Symbol of the action `x` | `csAction_x` | `cs_action_x` |
| Symbol of the evaluation `x` | `csEvaluation_x` | `cs_evaluation_x` |

The options of the command and its exit codes are the same.

Functions written with `CS_ACTION(x)` and `CS_EVALUATION(x)` need no change: the macros give the new symbols once the program is compiled again. It must be
compiled again, as the library no longer looks for the old symbols. A label written by hand must be changed: `asm("csAction_x")` becomes `asm("cs_action_x")`, and on
macOS `asm("_csAction_x")` becomes `asm("_cs_action_x")`. So must a function that has the symbol as its name, `void csAction_x(void)`. If you rename such a function
to `cs_action_x` and it has a label, rename its label too, or remove it: the label decides the symbol, and the check says `label of another name`. `cs_generate --check`
lists the functions that were forgotten.

## Files of the include folder

No file of `corstate/` was renamed, so the `#include` lines do not change.

| Old file | New file |
|---|---|
| `corstate/corstate.h` | the same |
| `corstate/types.h` | the same |
| `corstate/error.h` | the same |

The guard of `corstate.h` is now `CS_CORSTATE_H`, instead of `CORSTATE_H`.

## Python

The Python package took the names of PEP 8, as SharedMemory v2 has them. Here too only names changed.

| | Old name | New name |
|---|---|---|
| Package to import | `CorState` | `corstate` |
| Command that creates the missing functions | `python3 -m CorState.generate` | `python3 -m corstate.generate` |

The name of the project is still CorState, for `pip` too. The options of the command and its exit codes are the same. The classes, the exceptions, the constants
and the values of the enumerations keep their names, and so do the functions of your Python file: they have the names that the machine file gives.

### Methods

| Class | Old name | New name |
|---|---|---|
| `StateMachine` | `getName` | `get_name` |
| `StateMachine` | `loadJSON` | `load_json` |
| `StateMachine` | `checkIntegrity` | `check_integrity` |
| `StateMachine` | `addState` | `add_state` |
| `StateMachine` | `removeState` | `remove_state` |
| `StateMachine` | `getStates` | `get_states` |
| `StateMachine` | `addTransition` | `add_transition` |
| `StateMachine` | `removeTransition` | `remove_transition` |
| `StateMachine` | `getTransitions` | `get_transitions` |
| `StateMachine` | `getError` | `get_error` |
| `StateMachine` | `setReportHandler` | `set_report_handler` |
| `StateMachine` | `startTrace` | `start_trace` |
| `StateMachine` | `saveTrace` | `save_trace` |
| `StateMachine` | `stopTrace` | `stop_trace` |
| `State` | `getID` | `get_id` |
| `State` | `initBySFF` | `init_by_sff` |
| `State` | `readFields` | `read_fields` |
| `State` | `setName` | `set_name` |
| `State` | `getName` | `get_name` |
| `State` | `getLabel` | `get_label` |
| `State` | `addAction` | `add_action` |
| `State` | `hasAction` | `has_action` |
| `State` | `getActionName` | `get_action_name` |
| `State` | `setEncapsulation` | `set_encapsulation` |
| `State` | `getEncapsulation` | `get_encapsulation` |
| `State` | `setParent` | `set_parent` |
| `State` | `getParent` | `get_parent` |
| `Transition` | `getID` | `get_id` |
| `Transition` | `initByTFF` | `init_by_tff` |
| `Transition` | `readFields` | `read_fields` |
| `Transition` | `setInOutID` | `set_in_out_id` |
| `Transition` | `getInOutID` | `get_in_out_id` |
| `Transition` | `setInterrupt` | `set_interrupt` |
| `Transition` | `getInterrupt` | `get_interrupt` |
| `Transition` | `addEvaluation` | `add_evaluation` |
| `Transition` | `hasEvaluation` | `has_evaluation` |
| `Transition` | `getEvaluationName` | `get_evaluation_name` |
| `SMError` | `getDetail` | `get_detail` |

These did not change: `StateMachine.step`, `StateMachine.start`, `StateMachine.restart`, `StateMachine.stop`, `State.run`, `Transition.evaluate`.

### Parameters and fields

Parameters matter only to the calls that give them by name, `State(stateId=1)`.

| Where | Old name | New name |
|---|---|---|
| Parameter of `StateMachine.remove_state`, `State`, `SMError` | `stateId` | `state_id` |
| Parameter of `StateMachine.remove_transition`, `Transition` | `transitionId` | `transition_id` |
| Parameter of `State.set_parent` | `parentId` | `parent_id` |
| Field of `ErrorDetail`, `Event` and `SMError` | `stateId` | `state_id` |
| Field of `Event` | `transitionId` | `transition_id` |

### Modules

A program needs only `corstate`, and `corstate.corstate_error` for the exceptions other than `SMError`.

| Old name | New name |
|---|---|
| `CorState.Content` | `corstate.content` |
| `CorState.CorStateError` | `corstate.corstate_error` |
| `CorState.Definition` | `corstate.definition` |
| `CorState.Engine` | `corstate.engine` |
| `CorState.Integrity` | `corstate.integrity` |
| `CorState.Loader` | `corstate.loader` |
| `CorState.Lookup` | `corstate.lookup` |
| `CorState.Parents` | `corstate.parents` |
| `CorState.Report` | `corstate.report` |
| `CorState.State` | `corstate.state` |
| `CorState.StateMachine` | `corstate.state_machine` |
| `CorState.Trace` | `corstate.trace` |
| `CorState.Transition` | `corstate.transition` |
| `CorState.Types` | `corstate.types` |
| `CorState.UserFile` | `corstate.user_file` |
| `CorState.generate` | `corstate.generate` |

### Inside the package

A program does not call these. They are listed for a tool or a test that did.

| Module | Old name | New name |
|---|---|---|
| `content` | `readContent` | `read_content` |
| `content` | `parseContent` | `parse_content` |
| `content` | `makeError` | `make_error` |
| `content` | `findProblem` | `find_problem` |
| `content` | `findProblemInText` | `find_problem_in_text` |
| `content` | `findProblemInWord` | `find_problem_in_word` |
| `content` | `readWhole` | `read_whole` |
| `definition` | `Definition.isEmpty` | `Definition.is_empty` |
| `definition` | `Definition.getStates` | `Definition.get_states` |
| `definition` | `Definition.getTransitions` | `Definition.get_transitions` |
| `definition` | `Definition.addState` | `Definition.add_state` |
| `definition` | `Definition.addTransition` | `Definition.add_transition` |
| `definition` | `Definition.removeState` | `Definition.remove_state` |
| `definition` | `Definition.removeTransition` | `Definition.remove_transition` |
| `engine` | `Engine.setStructure` | `Engine.set_structure` |
| `engine` | `Engine.requestStop` | `Engine.request_stop` |
| `engine` | `Engine.isStepping` | `Engine.is_stepping` |
| `engine` | `Engine.isBeforeStart` | `Engine.is_before_start` |
| `integrity` | `Structure.getState` | `Structure.get_state` |
| `integrity` | `Structure.getPath` | `Structure.get_path` |
| `integrity` | `Structure.getTransitionsFrom` | `Structure.get_transitions_from` |
| `integrity` | `checkDefinition` | `check_definition` |
| `integrity` | `checkFunctions` | `check_functions` |
| `integrity` | `checkStates` | `check_states` |
| `integrity` | `checkTransitions` | `check_transitions` |
| `integrity` | `checkEnds` | `check_ends` |
| `integrity` | `checkInterrupts` | `check_interrupts` |
| `integrity` | `checkParents` | `check_parents` |
| `integrity` | `checkExits` | `check_exits` |
| `loader` | `MachineFile.getActionNames` | `MachineFile.get_action_names` |
| `loader` | `MachineFile.getEvaluationNames` | `MachineFile.get_evaluation_names` |
| `loader` | `readMachineFile` | `read_machine_file` |
| `loader` | `readState` | `read_state` |
| `loader` | `readTransition` | `read_transition` |
| `loader` | `getObject` | `get_object` |
| `loader` | `checkKinds` | `check_kinds` |
| `loader` | `connectFunctions` | `connect_functions` |
| `lookup` | `isFunctionName` | `is_function_name` |
| `lookup` | `checkPath` | `check_path` |
| `lookup` | `findFunctions` | `find_functions` |
| `lookup` | `findImported` | `find_imported` |
| `lookup` | `importFile` | `import_file` |
| `lookup` | `chooseModuleName` | `choose_module_name` |
| `lookup` | `forgetFile` | `forget_file` |
| `parents` | `hasParents` | `has_parents` |
| `parents` | `inferParents` | `infer_parents` |
| `parents` | `findLoop` | `find_loop` |
| `parents` | `findPath` | `find_path` |
| `report` | `Report.setHandler` | `Report.set_handler` |
| `report` | `Report.setTrace` | `Report.set_trace` |
| `report` | `Report.getTrace` | `Report.get_trace` |
| `report` | `Report.openStep` | `Report.open_step` |
| `report` | `Report.closeStep` | `Report.close_step` |
| `report` | `Report.setException` | `Report.set_exception` |
| `report` | `Report.setError` | `Report.set_error` |
| `report` | `Report.clearError` | `Report.clear_error` |
| `report` | `Report.getError` | `Report.get_error` |
| `trace` | `Room.copyEntries` | `Room.copy_entries` |
| `trace` | `Trace.setMachine` | `Trace.set_machine` |
| `trace` | `Trace.openStep` | `Trace.open_step` |
| `trace` | `Trace.addEvent` | `Trace.add_event` |
| `trace` | `Trace.closeStep` | `Trace.close_step` |
| `trace` | `describeEvent` | `describe_event` |
| `types` | `isWhole` | `is_whole` |
| `types` | `isID` | `is_id` |
| `types` | `readNumber` | `read_number` |
| `user_file` | `UserFile.isNew` | `UserFile.is_new` |
| `user_file` | `UserFile.getBinding` | `UserFile.get_binding` |
| `user_file` | `classifyValue` | `classify_value` |
| `user_file` | `listNames` | `list_names` |
| `generate` | `readMachine` | `read_machine` |
| `generate` | `warnUncertain` | `warn_uncertain` |
| `generate` | `listVariables` | `list_variables` |
| `generate` | `isWritable` | `is_writable` |
| `generate` | `simplifyNumbers` | `simplify_numbers` |

Private attributes and methods start with one underscore instead of two.

## From the 1.x version

Before version 2, the C library was 1.0, on the branch `C`, and the Python package was 0.1, up to `0.1.6-dev0`, on the branch `master`. Version 2 was written
again, and several rules changed: look at the machine first, then at the program.

### The machine file

A file of these versions is still read, if it follows the rules below. `cs_generate --check` in C, or `python3 -m corstate.generate --check` in Python,
tells whether it is accepted, and names the functions that are missing.

| Before | Now |
|---|---|
| A transition that leaves an encapsulating state is tried while its inner machine runs | It waits until the inner machine is finished, at `-X`. To leave earlier, add `"interrupt": true` to the transition. It is then tried first at each step: an evaluation that is always true leaves at once |
| Exactly one final transition | Any number, or none. The option `strict` of the loading asks for exactly one |
| Nothing tells which state contains another | The optional key `parent` of a state gives the ID of the one that contains it. Without any, it is worked out from the transitions, and a file that can be read in two ways is refused |
| In Python, and for the command in C, `Variable` and the transitions `in` and `out` must be there | `Variable` can be left out, and the transitions have any name. Only `"id_in": "inf"` makes the initial one, and `"id_out": "inf"` a final one |
| `encapsulation` must be there, in Python | It can be left out, and is then `false` |

These are refused when the file is loaded, with a message that gives the reason:

- a file that is not strict JSON: a comment, a comma before a closing bracket, `NaN`, a key written twice in one object;
- two states, or two transitions, with the same ID, and an ID that is not a whole number from 0 to 2147483646;
- a transition from or to a state that does not exist;
- an encapsulating state of ID 0, since `-0` is `0`: give it another number;
- one name used both as an action and as an evaluation;
- a function that does not exist.

[BEHAVIOR.md](BEHAVIOR.md#file-format) gives the whole format.

### What a machine does

| Before | Now |
|---|---|
| A blocked machine prints an error. In Python `start()` then returns as usual, in C it returns 1 | Nothing is printed. In Python `start()` raises `SMBlockedError`, in C `cs_start` returns `CS_STATUS_ERROR`. The error names the blocked state |
| In C, only an evaluation that returns `1` is true | Any result other than 0 is true |
| An evaluation can be called several times for one step | At most once |
| An encapsulating state stays active after its normal exit, so the state after it can run twice | It is left, with everything inside it |
| With two levels of inner machines or more, or with a transition that enters or leaves an inner machine directly, the machine loses track | Any depth works, and the actions of the levels entered run from the outermost one |
| In C, an action that does not exist is skipped, and an evaluation that does not exist is false | The file is refused, and the message lists all the names |
| In Python, loading writes an empty function in your file for each one that is missing | Loading never writes. `python3 -m corstate.generate` creates them, when you ask for it |
| An action can start its own machine | Refused. It can run another one |

An evaluation created by the old Python package and never completed returns nothing, so it is false, as before.

### C, 1.0 to 2.0

**Building.** Include `<corstate/corstate.h>` instead of `<CorState.h>`. The CMake target is still `CorState::CorState`. json-c is no longer needed.

**The functions that a file names** must be written with the macros `CS_ACTION` and `CS_EVALUATION`. The library no longer finds `void move()`, only
`CS_ACTION(move)`. The command rewrites them for you, in the files that the key `path` of the machine gives:

```console
> cs_generate --convert --dry-run robot.json  # prints the changes, and writes nothing
> cs_generate --convert robot.json
```

The functions given to `cs_set_st_action` and `cs_set_evaluation` need no macro. [README.md](../README.md#convert-functions-written-before-the-macros) tells
more about the conversion.

**The command** `generateStateMachine` is now `cs_generate`:

| Before | Now |
|---|---|
| `generateStateMachine -f robot.json` | `cs_generate robot.json` |
| `generateStateMachine -v` | `cs_generate --version` |

It writes the macros, and creates the variables of the machine too. It refuses a `path` that leaves the current folder, unless `--allow-outside` is given.

**Two results have another meaning.** The compiler does not tell it:

- `start` returned 0 when the machine was finished. `cs_start` returns `CS_STATUS_FINISHED`, which is not 0: write `cs_start(sm) == CS_STATUS_FINISHED`.
- `checkStateMachineIntegrity` returned 1 for a right machine. `cs_check_state_machine_integrity` returns an error code, `CS_ERR_OK`, which is 0, for a right machine.

**The functions.**

| Before | Now |
|---|---|
| `createStateMachine(name)` | `cs_create_state_machine(name)` |
| `getName(sm)` | `cs_get_name(sm)` |
| `freeStateMachine(&sm)` | `cs_free_state_machine(&sm)` |
| `loadJSONFile(sm, file)` | `cs_load_json_file(sm, file, strict)`, with `false` for `strict` |
| `checkStateMachineIntegrity(sm)` | `cs_check_state_machine_integrity(sm, strict)`, see above |
| `start(sm)` | `cs_start(sm)`, see above |
| `createState()` | `cs_create_state(id)`: you choose the ID |
| `getStID(state)` | `cs_get_st_id(state)` |
| `setStAction(state, function)` | `cs_set_st_action(state, function)` |
| `setStEncapsulatedModule(state, value)` | `cs_set_st_encapsulated_module(state, value)` |
| `getStEncapsulatedModule(state)` | `cs_get_st_encapsulated_module(state)` |
| `freeState(&state)` | `cs_free_state(&state)` |
| `addState(sm, state, 0)` | `cs_add_state(sm, state)` |
| `dellState(sm, id)` | `cs_remove_state(sm, id)` |
| `createTransition()` | `cs_create_transition(id)`: you choose the ID |
| `getTrID(transition)` | `cs_get_tr_id(transition)` |
| `setTrInOutID(transition, in, out)` | `cs_set_tr_in_out_id(transition, in, out)` |
| `getTrInOutID(transition, &in, &out)` | `cs_get_tr_in_out_id(transition, &in, &out)` |
| `setEvaluation(transition, function)` | `cs_set_evaluation(transition, function)` |
| `freeTransition(&transition)` | `cs_free_transition(&transition)` |
| `addTransition(sm, transition, 0)` | `cs_add_transition(sm, transition)` |
| `dellTransition(sm, id)` | `cs_remove_transition(sm, id)` |
| `INT_INFINITY`, `-INT_INFINITY` | `CS_INITIAL`, `CS_FINAL` |
| `StateMachine`, `State`, `Transition` | `cs_state_machine_t`, `cs_state_t`, `cs_transition_t` |

These have no counterpart:

- `addState(sm, json, 1)`, `addTransition(sm, json, 1)`, `initStByTFF`, `initTrByTFF` and `initSMByTFF`, which took objects of json-c: load a file.
- `action(state)` and `evaluate(transition)`: call your function.
- The fields of the structures, which are now hidden: use the functions.
- The lists and the dictionaries (`List`, `Dict`, `createList`, `createDict`...), which are now internal.

A machine built by hand must be checked with `cs_check_state_machine_integrity` before it is started: `cs_start` no longer does it.

### Python, 0.1 to 2.0

Write `corstate` instead of `CorState` in the `import` lines. The package is still installed as `CorState`, and needs Python 3.10 or later instead of 3.8. The key
`path` of the machine must name a file that ends with `.py`.

| Class | Before | Now |
|---|---|---|
| `StateMachine` | `getName()` | `get_name()` |
| `StateMachine` | `loadJSON(path)` | `load_json(path)` |
| `StateMachine` | `start()` | the same, and raises `SMBlockedError` when the machine is blocked |
| `StateMachine` | `addState(value, path)` | `add_state(value, path)` |
| `StateMachine` | `removeState(state_id)` | `remove_state(state_id)` |
| `StateMachine` | `getStates()` | `get_states()`, which gives a copy |
| `StateMachine` | `addTransition(value, path)` | `add_transition(value, path)` |
| `StateMachine` | `removeTransition(transition_id)` | `remove_transition(transition_id)` |
| `StateMachine` | `getTransitions()` | `get_transitions()`, which gives a copy |
| `State` | `getID()` | `get_id()` |
| `State` | `initBySFF(sff, module)` | `init_by_sff(sff, module)` |
| `State` | `addAction(action)` | `add_action(action)` |
| `State` | `setEncapsulation(value)` | `set_encapsulation(value)` |
| `State` | `getEncapsulation()` | `get_encapsulation()` |
| `Transition` | `getID()` | `get_id()` |
| `Transition` | `initByTFF(tff, module)` | `init_by_tff(tff, module)` |
| `Transition` | `setInOutID(ini, outi)` | `set_in_out_id(ini, outi)` |
| `Transition` | `getInOutID()` | `get_in_out_id()` |
| `Transition` | `addEvaluation(evaluation)` | `add_evaluation(evaluation)` |

`State.run` and `Transition.evaluate` did not change. `math.inf` and `-math.inf` still name the two ends of a machine, and are also `INITIAL` and `FINAL`.
`State()` and `Transition()` still take the next number, and also accept one: `State(1)`.

The exceptions keep their names, and are in `corstate.corstate_error` instead of `CorState.CorStateError`. All of them are now a `corstate.SMError`. What
is refused when a file is loaded raises one of them, also where the old package raised a `FileNotFoundError` or an error of `json`.
