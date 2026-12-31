# Changing a program to the new names

Before its first release, the C library took the naming of SharedMemory v2. Only names changed: a function does what it did, with the same
arguments, the same results and the same error codes. The machine files and the trace files are the same.

To move a program, replace the names of the tables below, whole words only, then compile it. The compiler finds what was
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
macOS `asm("_csAction_x")` becomes `asm("_cs_action_x")`. So must a function that has the symbol as its name, `void csAction_x(void)`. `cs_generate --check` lists
the functions that were forgotten.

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

To be written.
