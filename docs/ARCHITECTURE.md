# CorState — Code Architecture

How the C code is organized, and the rules that keep it maintainable. `docs/BEHAVIOR.md` says **what** a machine
does; this document says **where** each part of it lives. The organization follows SharedMemory-core.

---

## Layout

| Path | Content |
|---|---|
| `project/cs/` | The library: public headers in `include/corstate/`, one folder per group of modules in `src/`. |
| `project/tests/<module>/test_<module>.c` | One Unity program per module. `usage/` runs the same scenarios from C and from C++, `memory/` checks B18, `generateStateMachine/` runs the command, `data/` holds machines and the functions they name, `support/` what several tests share. |
| `project/tools/generateStateMachine/` | The command that creates missing functions (B20), see below. |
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
| dictionary | `src/container/dictionary.{h,c}` | B4 | Dictionaries that keep the order of insertion, which is the file order. Keys are compared by their type. |
| state | `src/machine/state.{h,c}` | B3 | One state and its action. |
| transition | `src/machine/transition.{h,c}` | B6, D2 | One transition and its evaluation. |
| stateMachine | `src/machine/stateMachine.{h,c}` | B19 | The machine: creation, adding, finding and removing states and transitions, forgetting a run, emptying, freeing. |
| report | `src/report/report.{h,c}` | D1, B13, B17 | The last error and its message; the events given to the handler. |
| parents | `src/integrity/parents.{h,c}` | B11, *File format* | Parents worked out from the transitions; questions about nesting. |
| lookup | `src/loader/lookup.{h,c}` | B13 | Name of a function → its address. The only module that uses `dlsym`. |
| integrity | `src/integrity/integrity.{h,c}` | B13, B14, D3 | Every check of a machine, loaded or built by hand; memory reserved for the steps (B18). |
| engine | `src/engine/engine.{h,c}` | B1–B12, B15, B16, B18, D1, D2 | The step, on which start is built; restart and stop. |
| loader | `src/loader/loader.{h,c}` | B13, B14, B20 | JSON file → states and transitions. The file is only read. How functions are found is a parameter, for the tool. |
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

## C and C++

The library is written in C11, and is used from C and from C++ alike: same header, same functions, same results.

- The public headers contain only what both languages accept: opaque types, plain `enum` and `struct`, macros that are
  integers, functions in `extern "C"`. No `_Atomic`, `restrict`, compound literal or cast needed. The internal headers are C
  only, and never installed.
- `tests/usage/scenarios.h` is compiled as C by `test_usage_c` and as C++ by `test_usage_cpp`: building by hand, loading,
  stepping, stopping, the error detail and the reports. A new public function gets its use there.
- `test_public_header_c` and `test_public_header_cpp` compile the header with strict warnings as errors.

The program is the same in both languages, except for the declaration of the functions that a file names:

| | C | C++ |
|---|---|---|
| Action | `void move(void);` | `void move() asm("move");` or `extern "C" void move();` |
| Evaluation | `int always(void);` | `int always() asm("always");` or `extern "C" int always();` |

```c
StateMachine* sm = csCreateStateMachine("robot");

if (csLoadJSONFile(sm, "robot.json", false) != CS_ERR_OK || csStart(sm) != CS_STATUS_FINISHED) {
    puts(csGetError(sm)->m_message);
}

csFreeStateMachine(&sm);
```
```cpp
StateMachine* sm = csCreateStateMachine("robot");

if (csLoadJSONFile(sm, "robot.json", false) != CS_ERR_OK || csStart(sm) != CS_STATUS_FINISHED) {
    std::cout << csGetError(sm)->m_message << std::endl;
}

csFreeStateMachine(&sm);
```

---

## Order of the checks

`csCheckStateMachineIntegrity` stops at the first refusal: IDs and the states they name, initial and final transitions,
interrupts, missing functions, parents, exits, then the memory of the steps. Each check relies on the ones before it: the
parents are only followed between states that exist, and the exits are only compared once the parents form no loop.

---

## Stop requests (B16)

`csStop` only sets `m_stopRequested`, so it is safe from another thread or a signal handler. The step looks at it before each
evaluation, before each action, also between two levels of a jump, and before it returns. Only the step that ends the machine
clears it: not `csRestart`, nor a check, nor a step made after the end.

---

## How a step allocates nothing (B18)

A step reads structures that are complete before it, and moves nodes that already exist.

- **States and transitions** stay in a `Dict`. Searching one walks its nodes and allocates nothing. The cost grows with
  the size of the machine, and is the price of keeping the original types.
- **The active states** are in `m_statesStack`, a `List`, outermost first. Adding to a `List` allocates a node, so the
  check first puts as many nodes in a second list, `m_spareStack`, as the deepest state has levels. During a step,
  `pushFromSpare` and `popLastToSpare` move nodes between the two lists. The data of a node is the address of `m_id` in the
  `State`, which lives as long as the machine.
- **The error message** of a blocked state is written in `m_message`, sized by the check for the longest one. The other error
  of a step, a machine that was not checked, is a fixed text.
- **Reports** are passed in a `CsEvent` on the stack of the step. What the handler does is up to the program.
- No module used by a step may call `printf`, `perror` or `fopen`. `printList` and `printDict` are for debugging only.
- `test_memory` proves it: the library is compiled a second time with its memory functions and `fopen` replaced by functions
  that count, and the standard outputs are captured.

---

## Finding the functions named by a file

Kept from the original: `dlsym` on the name of each action and evaluation. It answers one name at a time, so the loader
goes on after a missing one and lists them all (B13). The program must export its functions: the CMake target passes
`-rdynamic` to every program that links it. The limits:

- a `static` or hidden function is never found;
- a C++ function is found only under its plain name, given by `extern "C"` or by a label (`void name() asm("name");`);
- a function of a plugin opened with `dlopen` is found only if the plugin was opened with `RTLD_GLOBAL`;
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
| `State` | + `m_parentInferred` | B14: the message suggests `parent` keys; a new check infers this parent again, and keeps those that were given |
| `Transition` | + `m_interrupt` | D2: the `interrupt` key |
| `StateMachine` | `m_data`: `struct json_object*` → `cJSON*` | json-c is replaced by cJSON |
| `StateMachine` | + `m_spareStack` | B18 |
| `StateMachine` | + `m_situation` | *Exact order of a step*: just entered, running or done (B7, B8) |
| `StateMachine` | + `m_status` | *Exact order*, point 6: same result after the end |
| `StateMachine` | + `m_ready` | B14, B18: nothing runs unchecked or without its memory |
| `StateMachine` | + `m_stopRequested` | B16: atomic, because it is written by another thread |
| `StateMachine` | + `m_error`, `m_message`, `m_messageSize` | D1, B13 for the content; B18 for the reserved memory |
| `StateMachine` | + `m_reportHandler`, `m_reportData` | B17 |
| — | − `nb_states`, `nb_transitions` | B19: IDs are given to `csCreateState` and `csCreateTransition` |

Strings are not copied, as before: the names given to `csCreateStateMachine` and `csSetStName` must outlive the machine.
For a loaded machine, the names of the states point into `m_data`.

---

## Conventions

`python3 scripts/check_conventions.py` checks 1 to 4, in C, C++ (`.cpp`, `.hpp`), Python, CMake and shell files.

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

    cmake -B build && cmake --build build                  the library and its command: no network, no dependency
    cmake -B build -DBUILD_TESTS=ON                        also the tests: fetches Unity
    cmake -B build -DBUILD_TOOLS=OFF                       without generateStateMachine
    cmake -B build -DCMAKE_BUILD_TYPE=Debug                with the address and undefined behaviour sanitizers

Every source is compiled once, then packaged twice: `libCorState` (shared, installed, public headers only) and
`corstate_static` (tests and tools, internal headers reachable, not installed).

The tests from C++ are skipped only when there is no C++ compiler, and the summary of the configure step says so.

---

## generateStateMachine

The command of B20, in `project/tools/generateStateMachine/`. It uses the internal headers of the library, which never uses it.
Each module uses only those above it, and `util`.

| Module | Responsibility |
|---|---|
| util | Messages, exit codes, memory. |
| textFile | Reading a header or a source; replacing both of them only once both new contents are written next to them. |
| machineFile | The machine: its paths, the names of its functions once each, its variables. |
| tokenizer | C and C++ text → words, signs, strings, comments, newlines. |
| scanner | Tokens → the functions declared or defined, the comments that start the sections, the lines where something can be added. |
| completion | Where each addition goes, and the new text. A new file is a guard or nothing, completed in the same way. |
| generator | What is missing, and how it is written in C and in C++. |
| main | The command line. |

**One reader.** `loadMachine` of the loader does the work of `csLoadJSONFile`, with a `FunctionFinder` that says how a name
becomes a function: `dlsym` for the library, any name accepted for the tool. So both refuse the same files, with the same messages.
The tool also refuses what cannot be written: a name that is not an identifier, or used as an action and as an evaluation.

**Nothing is lost.** Lines are only added, between two lines that are outside of any declaration, comment, body, class,
namespace and condition. When braces or conditions do not agree, nothing is written. A file is not touched when nothing is missing.

**The answer of `--check`.** It is the one of `csLoadJSONFile` on the compiled program: `tests/generateStateMachine/answers/` has
one function for each reason, and compares both. A reason is given only when the two files make it certain. These cases give none:

- a function in a condition, with a word that may be a macro (`EXPORT void f();`), or after such a word alone on its line
  (`BEGIN_DECLS`), as the macro may hide `extern "C"`;
- a C++ source that includes other headers but not the one of `path`: they may include it. There is a warning only;
- an `inline` function with an attribute, or in C with a declaration that makes the compiler create it;
- hidden visibility, and a program linked without `-rdynamic`.

Two reasons follow a rule: the two files of `path` are taken to be complete, so a function defined in a third one is "missing" or
"declared but not defined"; and an `inline` function of C++ is always told, though it exists when other code happens to use it.

**What the scanner does not see**, since it does not compile the file:

- functions that come from a macro, or whose name is in parentheses: `void (f)(void);`. They would be created again;
- any file but the two of `path`: a function defined in a third file would be defined again, and the link would fail;
- the value of conditions, except `#if 0`: a function in `#ifdef X` counts as present, whatever `X` is;
- parameters and return types: `void f(int)` counts as `f`;
- braces opened in one branch of `#if` and in the other too: the file is refused.
