# CorState — Code Architecture

How the C code is organized, and the rules that keep it maintainable. `docs/BEHAVIOR.md` says **what** a machine
does; this document says **where** each part of it lives. The organization follows SharedMemory-core.

**Status: skeleton.** The API, the types and the build exist; the behaviour does not (see *State of the skeleton*).

---

## Layout

| Path | Content |
|---|---|
| `project/cs/` | The library: public headers in `include/corstate/`, one folder per group of modules in `src/`. |
| `project/tests/<module>/test_<module>.c` | One Unity program per module. `data/` holds machines and the functions they name. |
| `project/tools/generateStateMachine/` | The command that creates missing functions (B20). |
| `conformance/` | The cases shared with the Python version, and `targets/cs.py`, which runs them on this library. |
| `scripts/check_conventions.py` | Checks the conventions below. Run it on every change. |
| `docs/`, `cmake/`, `dependencies/` | Documents; package files and the check of exported symbols; Unity, for the tests only. |

---

## Modules

Paths are relative to `project/cs/`. Rules are those of `docs/BEHAVIOR.md`.

| Module | Files | Implements | Responsibility |
|---|---|---|---|
| public API | `include/corstate/corstate.h`, `types.h`, `error.h` | all | The only interface programs see. No source of its own: each function is implemented in the module it belongs to. |
| dataType | `src/container/dataType.{h,c}` | — | `List`, `Dict` and their nodes; comparison of values. |
| genericList | `src/container/genericList.{h,c}` | B18 | Lists; moving a node between two lists without allocating. |
| dictionary | `src/container/dictionary.{h,c}` | B4 | Dictionaries that keep the order of insertion, which is the file order. |
| state | `src/machine/state.{h,c}` | B3 | One state and its action. |
| transition | `src/machine/transition.{h,c}` | B6, D2 | One transition and its evaluation. |
| stateMachine | `src/machine/stateMachine.{h,c}` | B19 | The machine: creation, adding and removing states and transitions, freeing. |
| report | `src/report/report.{h,c}` | D1, B13, B17 | The last error and its message; the events given to the handler. |
| parents | `src/integrity/parents.{h,c}` | B11, *File format* | Parents worked out from the transitions; questions about nesting. |
| lookup | `src/loader/lookup.{h,c}` | B13 | Name of a function → its address. The only module that uses `dlsym`. |
| integrity | `src/integrity/integrity.{h,c}` | B13, B14, D3 | Every check of a machine, loaded or built by hand; memory reserved for the steps (B18). |
| engine | `src/engine/engine.{h,c}` | B1–B12, B15, B16, B18, D1, D2 | The step, on which start is built; restart and stop. |
| loader | `src/loader/loader.{h,c}` | B13, B14, B20 | JSON file → states and transitions. The file is only read. |
| cJSON | `src/vendor/cjson/` | — | Third-party JSON parser, unchanged copy. |

---

## Dependencies

A module may use only the modules in the layers **below** it.

| Layer | Modules |
|---|---|
| 5 | loader |
| 4 | integrity, engine |
| 3 | parents |
| 2 | report |
| 1 | state and transition, then stateMachine |
| 0 | dataType, genericList, dictionary, lookup, `vendor/`, and the public headers |

One exception, inherited: genericList and dictionary include each other, because a list can contain dictionaries
and the other way round.

- `cJSON` is used by loader, which reads the tree, and by stateMachine, which owns it and frees it.
- `csLoadJSONFile` ends by calling `csCheckStateMachineIntegrity`, so a file and a machine built by hand obey the same
  checks.
- `csCheckStateMachineIntegrity` works out the parents if none is given, checks, reserves the memory, then sets
  `m_ready`. Adding or removing anything clears it.

---

## How a step allocates nothing (B18)

A step reads structures that are complete before it, and moves nodes that already exist.

- **States and transitions** stay in a `Dict`. Searching one walks its nodes and allocates nothing. The cost grows with
  the size of the machine, and is the price of keeping the original types.
- **The active states** are in `m_statesStack`, a `List`, outermost first. Adding to a `List` allocates a node, so the
  check first puts as many nodes in a second list, `m_spareStack`, as the deepest state has levels. During a step,
  `pushFromSpare` and `popToSpare` move nodes between the two lists. The data of a node is the address of `m_id` in the
  `State`, which lives as long as the machine.
- **The error message** is written in `m_message`, sized by the check for the longest state name.
- **Reports** are passed in a `CsEvent` on the stack of the step. What the handler does is up to the program.
- No module used by a step may call `printf`, `perror` or `fopen`. `printList` and `printDict` are for debugging only.

---

## Finding the functions named by a file

Kept from the original: `dlsym` on the name of each action and evaluation. It answers one name at a time, so the loader
goes on after a missing one and lists them all (B13). The program must export its functions: the CMake target passes
`-rdynamic` to every program that links it. Three limits:

- a `static` function is never found;
- `dlsym` does not know types: a variable, or a function with other parameters, is accepted;
- the C library is searched too: a misspelt name that happens to be one of its functions (`pause`, `wait`) is found.

---

## Type changes

Every field of the original types is kept, renamed to `m_` + camelBack (`id_in` → `m_idIn`). `NodeList`, `List`,
`NodeDict`, `Dict` and `EqFunc` have no other change. `State`, `Transition` and `StateMachine` are defined in the internal
headers, and opaque for programs.

| Type | Change | Reason |
|---|---|---|
| `State` | + `m_name` | D1: the error gives the name of the blocked state |
| `State` | + `m_parentId` | B11 and *File format*: the `parent` key |
| `Transition` | + `m_interrupt` | D2: the `interrupt` key |
| `StateMachine` | `m_data`: `struct json_object*` → `cJSON*` | json-c is replaced by cJSON |
| `StateMachine` | + `m_spareStack` | B18 |
| `StateMachine` | + `m_situation` | *Exact order of a step*: just entered, running or done (B7, B8) |
| `StateMachine` | + `m_status` | *Exact order*, point 6: same result after the end |
| `StateMachine` | + `m_ready` | B14, B18: nothing runs unchecked or without its memory |
| `StateMachine` | + `m_parentsInferred` | B14: the message suggests `parent` keys; a new check infers them again |
| `StateMachine` | + `m_stopRequested` | B16: atomic, because it is written by another thread |
| `StateMachine` | + `m_error`, `m_message`, `m_messageSize` | D1, B13 for the content; B18 for the reserved memory |
| `StateMachine` | + `m_reportHandler`, `m_reportData` | B17 |
| — | − `nb_states`, `nb_transitions` | B19: IDs are given to `csCreateState` and `csCreateTransition` |

Strings are not copied, as before: the names given to `csCreateStateMachine` and `csSetStName` must outlive the machine.
For a loaded machine, the names of the states point into `m_data`.

---

## Conventions

`python3 scripts/check_conventions.py` checks 1 to 4.

1. **Header.** Every source file starts with the psioniq header. Update `Last Modified` with the file.
2. **Format and names.** `.clang-format` and `.clang-tidy` at the root are those of SharedMemory-core, byte for byte:
   change them there first. Functions, variables and parameters `camelBack`; types `CamelCase`; fields `m_camelBack`.
3. **Doc comment** on every function: sentences, one `@param` per parameter in order, `@return` unless `void`. In the
   header for public and module functions, above the definition for `static` ones and for the programs.
4. **No comment inside a function body.** Explain in the doc comment or here.
5. **Original types** stay as they are, unless a rule of `BEHAVIOR.md` forces a change. Add it to the table above.
6. **Public names** start with `cs` (functions) or `Cs` / `CS_` (new types and constants). They carry `CS_API`; the library
   is built with hidden visibility, and the test `api_exported_symbols` fails if anything else is exported.
7. **Errors** are `CsError` codes. The library prints nothing.
8. **Third-party code** lives in a folder named `vendor`, unchanged. `src/vendor/.clang-format` and `src/vendor/.clang-tidy`
   turn both tools off there, so the root files need no exception.

---

## Build

    cmake -B build && cmake --build build                  the library: no network, no dependency
    cmake -B build -DBUILD_TESTS=ON                        also the tests: fetches Unity
    cmake -B build -DBUILD_TOOLS=ON                        also generateStateMachine
    cmake -B build -DCMAKE_BUILD_TYPE=Debug                with the address and undefined behaviour sanitizers

Every source is compiled once, then packaged twice: `libCorState` (shared, installed, public headers only) and
`corstate_static` (tests and tools, internal headers reachable, not installed).

---

## State of the skeleton

**Real:** container (except the two functions below), state, transition, stateMachine, `csGetError`,
`csSetReportHandler`, `generateStateMachine`.

**Stubs:** all of lookup, loader, parents, integrity and engine; `clearError`, `reserveMessage`, `setError` and
`reportEvent`; `pushFromSpare` and `popToSpare`. They return `CS_ERR_NOT_IMPLEMENTED`, `CS_STATUS_ERROR` or a neutral value;
those that return nothing do nothing. `CS_ERR_NOT_IMPLEMENTED` disappears with the last of them. The tests of
`project/tests/api` start with `TEST_IGNORE_MESSAGE` until then.

**Known bugs, carried over on purpose:**

| Where | Bug |
|---|---|
| `removeFromListData` | Removes the node after the one that matches; never removes the last one; reads through NULL on an empty list. `test_genericList` fails because of it. |
| list and dictionary | `m_tail` is not updated when the last node is removed, nor by `insertToList`; adding afterwards uses freed memory or loses data. |
| `Dict` | Keys are compared with `strcmp` whatever `m_kType`: the IDs 0 and 256 are the same key, and an ID without a zero byte is read past its end. `testDictKeyAsNoType` relies on it, and has to change with the fix. |
| `getFromDictIndex`, `removeFromDictIndex` | Read through NULL when the index is outside the dictionary. |
| `popFromList` | Removes the first data, not the last. |
| `csRemoveState`, `csRemoveTransition` | Never free what they remove. |
| `csCreateStateMachine`, `csAddState`, `csAddTransition` | A lack of memory in the lists is not reported. |
| `generateStateMachine` | Writes one byte too many when the path has no folder; finds functions by looking for their name anywhere in a line; cuts lines at 255 characters; demands exactly one transition named `in` and one named `out`, against D3. |

The stack that kept the address of a local variable is gone with the old `start`.
