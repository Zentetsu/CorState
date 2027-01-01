# CorState — Code Architecture

How the C code is organized, and the rules that keep it maintainable. `docs/BEHAVIOR.md` says **what** a machine
does; this document says **where** each part of it lives. The organization follows SharedMemory-core.

---

## Layout

| Path | Content |
|---|---|
| `project/cs/` | The library: public headers in `include/corstate/`, one folder per group of modules in `src/`. |
| `project/tests/<module>/test_<module>.c` | One Unity program per module. `usage/` runs the same scenarios from C and from C++, `step/` checks B18, `memory/` refuses memory, `recorder/` and `trace/` save from other threads (T7), `machines/` checks B19 with threads, `cs_generate/` runs the command, `data/` holds machines and the functions they name, `support/` what several tests share. |
| `project/tools/cs_generate/` | The command that creates missing functions (B20), see below. |
| `python/` | The Python version. `python/ARCHITECTURE.md` describes it. |
| `conformance/` | The cases shared with the Python version, and `targets/cs.py`, which runs them on this library. |
| `examples/blink/` | A small machine to run and to replay, in C and in Python. In each language, a second program saves the trace while the machine runs. The test `example_blink` builds and runs all of them, with shorter pauses. |
| `scripts/check_conventions.py` | Checks the conventions below. Run it on every change. |
| `docs/`, `cmake/`, `dependencies/` | Documents; package files and the check of exported symbols; Unity, for the tests only. |

The C and the Python version are written separately, and both follow `docs/BEHAVIOR.md`. `conformance/` holds them together: the
same cases run on both, `reference/` is a model of the rules that checks the cases themselves, `differential.py` compares each version with
this model on random machines, and `traces.py` compares their trace files with those of the model.

---

## Modules

Paths are relative to `project/cs/`. Rules are those of `docs/BEHAVIOR.md`.

| Module | Files | Implements | Responsibility |
|---|---|---|---|
| public API | `include/corstate/corstate.h`, `types.h`, `error.h` | all | The only interface programs see. No source of its own: each function is implemented in the module it belongs to. |
| content | `src/loader/content.{h,c}` | *File format* | The text of a file: reading it, strict JSON in UTF-8, parsing under a lock, keys written twice, form of a function name. |
| data_type | `src/container/data_type.{h,c}` | — | `cs_list_t`, `cs_dict_t` and their nodes; comparison of values. |
| generic_list | `src/container/generic_list.{h,c}` | B18 | Lists; moving a node between two lists without allocating. |
| dictionary | `src/container/dictionary.{h,c}` | B4 | Dictionaries that keep the order of insertion, which is the file order. Keys are compared by their type. |
| state | `src/machine/state.{h,c}` | B3 | One state and its action. |
| transition | `src/machine/transition.{h,c}` | B6, D2 | One transition and its evaluation. |
| state_machine | `src/machine/state_machine.{h,c}` | B19 | The machine: creation, adding, finding and removing states and transitions, forgetting a run, emptying, freeing; the refusal of calls from inside a step. |
| report | `src/report/report.{h,c}` | D1, B13, B17, T3 | The last error and its message; the events given to the handler and to the trace. |
| recorder | `src/trace/recorder.{h,c}` | T2, T4–T9, T11 | The steps kept in memory, and their copy from another thread. It knows neither the machine nor the file. |
| trace | `src/trace/trace.c` | T7, T12, *The trace file* | The three public functions; the file. |
| parents | `src/integrity/parents.{h,c}` | B11, *File format* | Parents worked out from the transitions; questions about nesting. |
| lookup | `src/loader/lookup.{h,c}` | B13 | Name of a function → its address. The only module that uses `dlsym`, and that knows the prefixes of the symbols. |
| integrity | `src/integrity/integrity.{h,c}` | B13, B14, D3 | Every check of a machine, loaded or built by hand; memory reserved for the steps (B18). |
| engine | `src/engine/engine.{h,c}` | B1–B12, B15, B16, B18, D1, D2, T6 | The step, on which start is built, and where a recorded step begins and ends; restart and stop. |
| loader | `src/loader/loader.{h,c}` | B13, B14, B20 | JSON file → states and transitions. The file is only read. How functions are found is a parameter, for the tool. |
| cJSON | `src/vendor/cjson/` | — | Third-party JSON parser, unchanged copy. |

---

## Dependencies

A module may use only the modules in the layers **below** it.

| Layer | Modules |
|---|---|
| 5 | loader |
| 4 | integrity, engine |
| 3 | parents, trace |
| 2 | report |
| 1 | state and transition, then state_machine |
| 0 | data_type, generic_list, dictionary, lookup, content, recorder, `vendor/`, and the public headers |

One exception, inherited: generic_list and dictionary include each other, because a list can contain dictionaries
and the other way round.

- `cJSON` is used by content, which parses, by loader, which reads the tree, and by state_machine, which owns it and frees it.
- `cs_load_json_file` ends by calling `cs_check_state_machine_integrity`, so a file and a machine built by hand obey the same
  checks.
- `cs_check_state_machine_integrity` works out the parents if none is given, checks, reserves the memory, then sets
  `ready`. Adding or removing anything clears it.

---

## C and C++

The library is written in C11, and is used from C and from C++ alike: same header, same functions, same results.

- The public headers contain only what both languages accept: opaque types, plain `enum` and `struct`, macros that are
  integers, functions in `extern "C"`. No `_Atomic`, `restrict`, compound literal or cast needed. The internal headers are C
  only, and never installed.
- `tests/usage/scenarios.h` is compiled as C by `test_usage_c` and as C++ by `test_usage_cpp`: building by hand, loading,
  stepping, stopping, the error detail and the reports. A new public function gets its use there.
- `test_public_header_c` and `test_public_header_cpp` compile the header with strict warnings as errors.

The program is the same in both languages, also for the functions that a file names, `CS_ACTION(move);` and
`CS_EVALUATION(always);`. The test compiles these macros in C11, C17 and C23, and in C++11 to C++23, with strict warnings as errors.

```c
cs_state_machine_t* sm = cs_create_state_machine("robot");

if (cs_load_json_file(sm, "robot.json", false) != CS_ERR_OK || cs_start(sm) != CS_STATUS_FINISHED) {
    puts(cs_get_error(sm)->message);
}

cs_free_state_machine(&sm);
```
```cpp
cs_state_machine_t* sm = cs_create_state_machine("robot");

if (cs_load_json_file(sm, "robot.json", false) != CS_ERR_OK || cs_start(sm) != CS_STATUS_FINISHED) {
    std::cout << cs_get_error(sm)->message << std::endl;
}

cs_free_state_machine(&sm);
```

---

## Reading a file

`cs_content_find_text_problem` checks the whole grammar of RFC 8259 before cJSON sees the text, so what cJSON tolerates never matters, and its
only failure left is a lack of memory. The message gives the first problem and its place, for example
`robot.json is not strict JSON, line 3, column 13: a number that starts with a useless 0`. The column counts characters.

- It calls no function inside itself: what is open is kept in an array of `CS_CONTENT_MAX_NESTING` characters. cJSON calls itself for each
  level, so this limit also bounds the stack that a file can use.
- UTF-8 and NUL characters are checked first, in the whole file. The other problems are found in the order of the text.
- Keys written twice are found afterwards, in the tree, as two keys can be written differently (`"a"` and `"\u0061"`).

---

## Order of the checks

`cs_check_state_machine_integrity` stops at the first refusal: IDs and the states they name, initial and final transitions,
interrupts, missing functions, parents, exits, then the memory of the steps. Each check relies on the ones before it: the
parents are only followed between states that exist, and the exits are only compared once the parents form no loop.

---

## Stop requests (B16)

`cs_stop` only sets `stop_requested`, so it is safe from another thread or a signal handler. The step looks at it before each
evaluation, before each action, also between two levels of a jump, and before it returns. Only the step that ends the machine
clears it: not `cs_restart`, nor a check, nor a step made after the end.

---

## Calls from inside a step

An action, an evaluation or the report handler could change the machine that is calling it. `cs_step` sets `stepping` for as
long as it may call the program, and these functions begin with `cs_state_machine_refuse_nested_call`, which reads it:

| Function | What the nested call gives |
|---|---|
| `cs_step`, `cs_start` | `CS_STATUS_ERROR` |
| `cs_add_state`, `cs_add_transition` | `CS_ERR_NESTED_CALL`; what was to be added still belongs to the caller |
| `cs_load_json_file`, `cs_check_state_machine_integrity`, `cs_start_trace` | `CS_ERR_NESTED_CALL` |
| `cs_restart`, `cs_remove_state`, `cs_remove_transition`, `cs_stop_trace` | nothing |
| `cs_free_state_machine` | nothing; the pointer is not set to NULL |

- In every case nothing is done, and `cs_get_error` holds `CS_ERR_NESTED_CALL` with the name of the function. `status` is not
  touched, so the step that is running, and the next ones, give the results they would have given.
- Only an empty error is replaced. So the first refusal is kept, and one made while `CS_EVENT_ERROR` is reported does not hide
  the blocked state. In the other direction, a blocked state replaces a refusal.
- `cs_stop`, `cs_get_error`, `cs_get_name`, `cs_set_report_handler` and `cs_save_trace` are allowed.
- The flag belongs to one machine: an action may load, step and free another machine.
- `stepping` is a plain `bool`, unlike `stop_requested`. It is only used by the thread that steps the machine, and `cs_stop`,
  the one function meant for other threads, does not read it. It does not protect a machine used by two threads.
- An action that never returns to its step, by `longjmp`, a C++ exception or the end of its thread, leaves the flag set. The
  machine then refuses everything. A refusal is better than going on from the middle of a step.
- `cs_state_machine_refuse_nested_call` writes `error` itself, as it is needed below the layer of report.

---

## How a step allocates nothing (B18)

A step reads structures that are complete before it, and moves nodes that already exist.

- **States and transitions** stay in a `cs_dict_t`. Searching one walks its nodes and allocates nothing. The cost grows with
  the size of the machine, and is the price of keeping the original types.
- **The active states** are in `states_stack`, a `cs_list_t`, outermost first. Adding to a `cs_list_t` allocates a node, so the
  check first puts as many nodes in a second list, `spare_stack`, as the deepest state has levels. During a step,
  `cs_generic_list_push_from_spare` and `cs_generic_list_pop_last_to_spare` move nodes between the two lists. The data of a node is the address of `id` in the
  `cs_state_t`, which lives as long as the machine.
- **The error message** of a blocked state is written in `message`, sized by the check for the longest one. The other errors
  of a step, a machine that was not checked and a nested call, are fixed texts.
- **Reports** are passed in a `cs_event_t` on the stack of the step. What the handler does is up to the program.
- **The trace** is written in memory taken by `cs_start_trace`, see below. A recorded step also reads the clock once. The C library does it without
  a system call, except on some old systems, so the trap below allows this one call.
- No module used by a step may call `printf`, `perror` or `fopen`. `cs_generic_list_print` and `cs_dictionary_print` are for debugging only.
- `test_step` proves it, for the C library as well as for this one. The steps run in a child process where the memory functions
  of the whole process are replaced by functions that count, and where the kernel ends the process at its first system call:
  opening a file, printing, `mmap`. The program also plants each kind of call, and checks that the trap sees it. Linux with glibc
  only, and compiled without sanitizers in every build, as they make system calls of their own.
- `test_memory` is about loading: it refuses each allocation in turn.

---

## Threads (B19)

Machines share nothing that is written, except the static error of cJSON (`global_error`), which each parse writes. So
`cs_content_parse_text` holds a lock around the parser. It is held neither while the file is read, nor while the functions are searched, nor
by any step. The vendored file is unchanged.

| Functions | From several threads |
|---|---|
| all, on different machines | at the same time |
| `cs_stop` | at any time, from any thread and from a signal handler, until the machine is freed |
| `cs_save_trace` | at the same time as `cs_step`, `cs_start`, `cs_restart`, `cs_stop`, `cs_get_error` and other saves, from any thread. Not from a signal handler, as it takes memory and writes a file. Not at the same time as a function that changes, checks, loads or frees the machine, nor as the two below |
| `cs_start_trace`, `cs_stop_trace` | one thread at a time, as the others: end the saves of the other threads first |
| all others, on the same machine | one thread at a time: the program must synchronize them. This includes `cs_get_error`, whose text changes with the machine |
| `cs_create_state_machine`, `cs_create_state`, `cs_create_transition` | at the same time |

- An action shared by machines of several threads is called by these threads at the same time.
- The lock belongs to this library. A program that calls its own copy of cJSON is not concerned: ours is not exported.
- Do not call `fork` in a thread while another one loads, then load in the child: the lock may stay held there. The same is true
  of `malloc` in many C libraries.
- `setlocale` must not be called while another thread loads: the parser reads the decimal point of the program.

---

## The trace (T1–T12)

`cs_start_trace` gives the machine a `cs_recorder_t`. `cs_report_event` adds each event to it, beside the handler, and `cs_step` tells it where a step begins
and ends. Without a trace, a step only finds `recorder` NULL: once by itself, and once for each event.

**The memory** is taken at once, and written, so that the system really gives it then and not during a step.

| Ring | Places | Bytes each | Content |
|---|---|---|---|
| cells | `size` + 1 | 48 | A step: its first event, the number of steps before it, its time, then the last, the shortest and the longest of a repeated one |
| events | 2 × `size` | 8 | A type and an ID |

So `size` events take 64 bytes each, and 10,000 events 640 kB. A step has 2 events most of the time, so 5,000 steps then. A cell has no count: it is the
difference with the number of steps before the next one. The number of steps lost is the one before the oldest step kept.
The text of an error is not recorded: `cs_save_trace` makes it again from the state, with the function that made it for `cs_get_error`.

**A step never waits for a save**, as nothing is locked. One thread steps the machine and writes. Any number of threads read, and write nothing
that a step looks at:

1. The running step puts its events in the ring after those that are kept, where the second half always leaves room for them. At its end, it fills a new
   cell, or changes only the state when it repeats the step before it (T5).
2. The state is eight numbers: where the steps kept begin and end, how many steps were ever made, and the three values of the newest step that may still
   change. It has 64 copies, 4 kB in all, written in turn. The step writes the oldest one, then adds one to `version`, which modulo 64 tells which one to read.
3. A save reads the state, copies the steps and their events, then reads the state again. The steps that are not in the second state may have been written
   again meanwhile: they are left out, and counted as lost. The file is written from the copy, afterwards.

A step only writes in places that the published state does not keep. So a save made while the stepping thread is stopped by the system, even in the middle of
its writes, succeeds at once: it does not wait either. It starts again in two cases only. It reads the eight numbers of the state again when 63 steps or more
ended while it read them: the copy it reads is written again during the 64th, which may have begun. And it copies the steps again when the machine replaced the
whole room during the copy, which takes much less time than making the steps, unless the room holds only a few.

Every number shared is atomic, written with *release* and read with *acquire*: a reader that sees a number written by a later step also sees the state
published before it, hence step 3. There is no lock-free atomic of 64 bits on some processors of 32 bits (ARMv6 and older): there the compiler
puts a short lock around each number.

`test_recorder` checks each copy made during 200,000 steps against what each step did, for rooms of 1 to 5,000 events. `test_trace` does the same with
files saved by two threads. Both run under ThreadSanitizer.

**The file** is created beside the target, under the first free name `<target>.<n>.tmp`, then renamed. A link stays a link, and its target is replaced. The new
file has the permissions of any new file, and not those of the one it replaces. A program killed during a save leaves its `.tmp` file. The
data is not forced to the disk, so a power cut can lose the last save.

**An empty trace (T9).** The change itself empties the trace, in `forget_check`, as the steps would name states already freed. Until a check accepts the machine
(`known`), the first line has neither states nor transitions.

---

## Finding the functions named by a file

The file says `"action": "move"`. The library looks for the symbol `cs_action_move` with `dlsym`, and for `cs_evaluation_always` for
an evaluation (B13). It answers one name at a time, so the loader goes on after a missing one and lists them all. The prefix keeps
apart what the user wrote for a machine and everything else that a program holds: a function of the C library, `main` or a variable
never has such a symbol, so nothing has to be recognized.

**The macros.** `CS_ACTION(move)` is a declaration that carries the symbol, then the declarator again, so that the same text is valid
before `;` and before `{`:

```c
void move(void) __asm__("cs_action_move") __attribute__((visibility("default")));
void move(void)
```

- The program calls `move()` as usual. Only the symbol changes, and it is the same in C and in C++, so a function can be written in
  one language and declared in the other.
- The attribute makes the function visible in a program compiled with `-fvisibility=hidden`.
- On macOS the compiler does not add the `_` of C symbols to a label, so the macro does. Tested with Apple clang on arm64.
- With `-Wredundant-decls`, which is neither in `-Wall` nor in `-Wextra`, GCC warns at each `CS_ACTION(move);` and at each
  definition: the function is declared twice. A label is not allowed on a definition, so this cannot be avoided. clang says nothing.

**By hand.** Only the symbol counts: `void cs_action_move(void)` in C, the same in `extern "C"` or `void move() asm("cs_action_move")`
in C++, are found on Linux. On macOS the label must hold the `_` itself, `asm("_cs_action_move")`, as `dlsym` adds it to the name that it looks for;
the function without a label, in C or in `extern "C"`, needs nothing and is found on both. `CS_ACTION` and `CS_EVALUATION` are the portable way.

**The limits:**

- a `static` function is never found;
- the program must export its functions: the CMake target passes `-rdynamic` to every program that links it;
- two sources that define the same action cannot be linked together (`multiple definition of cs_action_move`), even for two machines,
  and even if they are in two C++ namespaces. Two machines that name the same action share it, or need two names. Two shared
  libraries can both have it: the first one in the order of search is used for all the machines;
- one name is either an action or an evaluation in a file, though the symbols differ: a file must mean the same in Python;
- the plain name must still be free: `CS_ACTION(pause)` is right, but not in a file that includes `<unistd.h>`;
- the macro comes before the first call of the function in a file, as clang refuses to name a function that is already used;
- a function of a plugin opened with `dlopen` is found only if the plugin was opened with `RTLD_GLOBAL`;
- a function written by hand with other parameters or another result is accepted: a compiled program keeps no trace of them.

---

## Known limits

- **Deep nesting and large machines are slow.** The check compares each exit with the nesting, and a step searches the states one by
  one. Measured by an independent review: 4,000 states inside each other take 72 s to load; one jump through 1,000 levels takes
  1.7 s. 20,000 states, in a chain or side by side, take from 5 to 7 s to load. Machines of some hundred states are not concerned.
- **A state or a transition changed after the check**, which is not allowed, is not seen by the trace (T9), as it does not know its machine. The
  first line and the names in the errors are then the new ones.
- **Objects and lists nested more than 64 levels deep** are refused, the outermost object being the first level (rule 1.7).

---

## Type changes

Every field of the original types is kept, in `snake_case` (`id_in`). `cs_node_list_t`, `cs_list_t`,
`cs_node_dict_t`, `cs_dict_t` and `cs_eq_func_t` have no other change. `cs_state_t`, `cs_transition_t` and `cs_state_machine_t` are defined in the internal
headers, and opaque for programs.

| Type | Change | Reason |
|---|---|---|
| `cs_state_t` | + `name` | D1: the error gives the name of the blocked state |
| `cs_state_t` | + `parent_id` | B11 and *File format*: the `parent` key |
| `cs_state_t` | + `parent_inferred` | B14: the message suggests `parent` keys; a new check infers this parent again, and keeps those that were given |
| `cs_state_t`, `cs_transition_t` | + `owned` | Adding the same one twice, or freeing one that a machine owns, would free it twice |
| `cs_state_t`, `cs_transition_t` | `action`, `evaluation`: `()` → `(void)` | A declaration without prototype is deprecated in every version of C, and means `(void)` in C23 |
| `cs_transition_t` | + `interrupt` | D2: the `interrupt` key |
| `cs_state_machine_t` | `data`: `struct json_object*` → `cJSON*` | json-c is replaced by cJSON |
| `cs_state_machine_t` | + `spare_stack` | B18 |
| `cs_state_machine_t` | + `situation` | *Exact order of a step*: just entered, running or done (B7, B8) |
| `cs_state_machine_t` | + `status` | *Exact order*, point 6: same result after the end |
| `cs_state_machine_t` | + `ready` | B14, B18: nothing runs unchecked or without its memory |
| `cs_state_machine_t` | + `stepping` | A call from inside a step is refused instead of breaking it |
| `cs_state_machine_t` | + `stop_requested` | B16: atomic, because it is written by another thread |
| `cs_state_machine_t` | + `error`, `message`, `message_size` | D1, B13 for the content; B18 for the reserved memory |
| `cs_state_machine_t` | + `report_handler`, `report_data` | B17 |
| `cs_state_machine_t` | + `recorder` | T1: the trace, or NULL |
| `cs_state_machine_t` | + `known` | T9: the file describes only a machine that a check accepted |
| — | − `nb_states`, `nb_transitions` | B19: IDs are given to `cs_create_state` and `cs_create_transition` |

Strings are not copied, as before: the names given to `cs_create_state_machine` and `cs_set_st_name` must outlive the machine.
For a loaded machine, the names of the states point into `data`.

---

## Conventions

`python3 scripts/check_conventions.py` checks 1 to 4, in C, C++ (`.cpp`, `.hpp`), Python, CMake and shell files.

1. **Header.** Every source file starts with the psioniq header. Update `Last Modified` with the file.
2. **Format and names.** `.clang-format` at the root is the one of SharedMemory-core, byte for byte: change it there first. The names
   follow its rules too, and `.clang-tidy` asks for them. `docs/MIGRATION.md` gives the names used before.
   - Functions, variables, parameters and fields are in `snake_case`, with acronyms in lower case (`cs_load_json_file`). Types end with
     `_t`. Macros and the values of enumerations are in `UPPER_CASE`.
   - One prefix for each module. `cs_` alone is for the public functions. A function of the library that is neither public nor `static` has the name of its file
     too: `cs_report_set_error`, `cs_generic_list_add`. In `cs_generate`, it starts with `csg_` and the name of its file: `csg_scanner_scan_text`.
     A `static` function has no prefix.
   - A type declared in a header starts with `cs_`, also in `cs_generate` and in the tests: `cs_scan_t`. One that a source keeps for itself does not: `cell_t`.
   - Guards of headers are `CS_<FILE>_H`, and the macros of an internal header start with `CS_<FILE>_`.
   - Files and folders are in lower case, with underscores between the words.
   - A function or a variable that a machine file names keeps the name that this file gives (`readConfig`), whatever its case: it belongs to the user, and is the same
     in C and in Python. So do the names that Unity imposes, `setUp` and `tearDown`.
3. **Doc comment** on every function: sentences, one `@param` per parameter in order, `@return` unless `void`. In the
   header for public and module functions, above the definition for `static` ones and for the programs.
4. **No comment inside a function body.** Explain in the doc comment or here.
5. **Original types** stay as they are, unless a rule of `BEHAVIOR.md` forces a change. Add it to the table above.
6. **Public names** start with `cs_` (functions and types) or `CS_` (constants). The functions carry `CS_API`; the library
   is built with hidden visibility, and the test `api_exported_symbols` fails if anything else is exported: a name without `cs_`, or with the
   prefix of a module. A new module is added to the list of `cmake/check_exported_symbols.cmake`.
7. **Errors** are `cs_err_t` codes. The library prints nothing.
   A new public function accepts NULL, and is added to `test_null` in `tests/usage/scenarios.h`. One that changes a machine starts with `cs_state_machine_refuse_nested_call`, and is added to `nested_calls` in `tests/usage/scenarios.h`.
8. **Third-party code** lives in a folder named `vendor`, unchanged. `src/vendor/.clang-format` and `src/vendor/.clang-tidy`
   turn both tools off there, so the root files need no exception.

---

## Build

    cmake -B build && cmake --build build                  the library and its command: no network, no dependency
    cmake -B build -DBUILD_TESTS=ON                        also the tests: fetches Unity
    cmake -B build -DBUILD_TOOLS=OFF                       without cs_generate
    cmake -B build -DCMAKE_BUILD_TYPE=Debug                with the address and undefined behaviour sanitizers
    cmake -B build -DSANITIZE_THREAD=ON                    with the thread sanitizer instead, whatever the build type

Every source is compiled once, then packaged twice: `libCorState` (shared, installed, public headers only) and
`corstate_static` (tests and tools, internal headers reachable, not installed).

Another compiler is chosen with the usual variables, in a folder of its own. Before a release, run the tests with each
of these, with no warning and no failure:

    cmake -B build/release -DBUILD_TESTS=ON
    cmake -B build/debug -DBUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
    CC=clang CXX=clang++ cmake -B build/clang -DBUILD_TESTS=ON
    CC=clang CXX=clang++ cmake -B build/clangDebug -DBUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
    CC=clang CXX=clang++ cmake -B build/thread -DBUILD_TESTS=ON -DSANITIZE_THREAD=ON
    cmake --build build/thread && ctest --test-dir build/thread          the same for each folder

`SANITIZE_THREAD` needs the package `libtsan` with GCC; clang brings its own. A race makes the test fail. Four tests
use threads, and synchronize nothing else, as this would hide a race: `test_stops_at_any_time` of `test_engine`, for `cs_stop`,
`test_machines`, which loads, checks and runs machines in eight threads, `test_recorder` and `test_trace`, for the saves. This build is the only one
that proves B16, B19 and T7: it is required before a release.

The tests from C++ are skipped only when there is no C++ compiler, and the summary of the configure step says so.

---

## cs_generate

The command of B20, in `project/tools/cs_generate/`. It uses the internal headers of the library, which never uses it.
Each module uses only those above it, and `util`.

| Module | Responsibility |
|---|---|
| util | Messages, exit codes, memory. |
| paths | What a path of the machine may be: extension, inside of the current folder, same file as another. |
| text_file | Reading a header or a source; replacing several of them only once all the new contents are written next to them. |
| machine_file | The machine: its paths, those of `sources`, the names of its functions once each, its variables. |
| tokenizer | C and C++ text → words, signs, strings, comments, newlines. |
| scanner | Tokens → the functions declared or defined, the comments that start the sections, the lines where something can be added. |
| label | The symbol that a label can be, with the macros that the files define. |
| completion | Where each addition goes, and the new text. A new file is a guard or nothing, completed in the same way. |
| sources | The files of the machine once read, the two of `path` then those of `sources`: the form of each function in each, and the reason why one would not be found. |
| variable | The type and the value of a variable, from its value in the file. |
| generator | What is missing, and how it is written. |
| diff | What the dry run of the conversion prints. |
| conversion | The functions of before the macros, rewritten. |
| main | The command line. |

**One reader.** `cs_loader_load_machine` of the loader does the work of `cs_load_json_file`, with a `cs_function_finder_t` that says how a name
becomes a function: `dlsym` for the library, any name accepted for the tool. So both refuse the same files, with the same messages.
The tool also refuses what cannot be written: a keyword, `main`.

**A machine file is not trusted.** It may come from somebody else, and it names the files to read and to write.

- `path` must be a header (`.h`, `.hpp`, `.hh`, `.hxx`) then a source (`.c`, `.cpp`, `.cc`, `.cxx`), whatever the options.
- Both must be in the current folder, once `..` and links are followed. Otherwise the message names the path and the option
  that allows it, `--allow-outside`.
- They must be two files, also through links. All of this is exit code 3, with `--check` too.
- `sources` must be a list of texts, each with one of these extensions, a header or a source in any order. The same rules about the
  folder and the links apply, and no file may be there twice, nor be one of `path`: exit code 3. A listed file that does not exist or
  cannot be read is exit code 4, as for the files of `path`. Only `--convert` writes in them.
- The text of a variable is written as a literal that gives the same bytes in C and in C++: quotes, backslashes and `?` (trigraphs)
  are escaped, everything that is not printable ASCII is in octal. `test_generated_text` compiles it and compares.
- A variable with the name of a function of the machine is left to the user, with a message.

**Replacing the files.** All the new contents are written first, next to the files, then renamed. When one rename fails, the
files already replaced get their old content back, or are removed if they did not exist, so exit code 4 means that nothing changed. If even that
fails, a message names the file that holds the old content. A link stays a link, and one that leads nowhere is refused. The
permissions are kept, and also the owner and the group when the user may give them; otherwise the file belongs to the user, without
its setuid and setgid bits. The other names of a file (hard links) keep the old content. Access lists (ACL) are lost.

**Nothing is lost.** Lines are only added, between two lines that are outside of any declaration, comment, body, class,
namespace and condition. When braces or conditions do not agree, nothing is written. A file is not touched when nothing is missing.

**Several files.** A declaration of a header counts for every source. Then each source is judged alone, in its own language: a source
`.c` of a program in C++ needs no `extern "C"`. The function is found when one source has it right. Otherwise the reason is the one of the
first source that defines it, or else that declares it. A function that only a file of `sources` defines gets no declaration in the header
of `path`.

**The variables.** The type comes from the value alone (rule 1.8), as cJSON keeps no spelling. A `double` is written with 15
digits, or with 16 or 17 when it could not be read back otherwise. A variable exists when any file uses its name outside of functions and
classes, or defines a macro with this name. `test_variables_c` and `test_variables_cpp` compile the whole table and read it back.

**The answer of `--check`.** It is the one of `cs_load_json_file` on the compiled program: `tests/cs_generate/answers/` has
one function for each reason, and compares both. The reasons are listed in the README. A reason is given only when the
files make it certain. The variables never change the answer. These cases give no reason:

- a function under its prefixed symbol in a condition, with a word that may be a macro (`EXPORT void f();`), or after such a word alone on its line
  (`BEGIN_DECLS`), as the macro may hide `extern "C"`;
- a source with a plain definition that includes some headers but not the one with the macro: they may include it;
- an `inline` function with an attribute, or in C with a declaration that makes the compiler create it;
- hidden visibility of a function written by hand, and a program linked without `-rdynamic`.

`old form` is told even in these cases: whatever surrounds a plain `void move();`, its symbol is not `cs_action_move`.

Two reasons follow a rule: the files of `path` and `sources` are taken to be complete, so a function defined in another one is "missing" or
"declared but not defined"; and an `inline` function of C++ is always told, though it exists when other code happens to use it.

**The system.** A label is compared as the compiler takes it, for one system: `cs_action_move` for Linux, `_cs_action_move` for macOS (B13).
The system is the one that the command runs on, or the one of `--system`: `--system linux` on a Mac, for the code of a robot that runs Linux.
`sources` holds it, and nothing else depends on it.

- A label that is right for the other system gives the reason `label of another system`, even when the function has no definition: the
  command creates nothing, as a macro would contradict the label. It wins over `old form`, as the definition of such a function
  is written with the plain name.
- A label decides the symbol, whatever the name of the function is. So a function written by hand as `cs_action_move`, with a label that is right for neither
  system, such as `asm("csAction_move")`, gives the reason `label of another name`, also without a definition and also when `extern "C"` is missing in C++. The command creates
  nothing: `CS_ACTION(move) {}` beside it compiles, as the two functions have two symbols, but it is another function, empty, that the machine would call instead. A function
  that is called otherwise, `void go(void) asm("csAction_move")`, says nothing of `move`, and the plain name with such a label, `void move(void) asm("csAction_move")`, is the old form.
- When several things are true, the first of these is told: a form that loads (nothing is told), `wrong macro`, `label of another system`, `label of another name`, `old form`, `missing`.
  Between two labels, in two branches of `#if` or on two functions, the order of the text does not count. `CS_ACTION(move);` declared, without its definition, does not
  hide a `cs_action_move` that is defined with a wrong label.
- A program may have both labels, one in each branch of an `#ifdef __APPLE__`: the right one wins, and nothing is told.
- The parts of a label are joined, as the compiler does: `asm("_" "cs_action_move")` is a label for macOS. The scanner keeps the names, and
  `label` gives them their values: `CS_ACTION_PREFIX`, `CS_EVALUATION_PREFIX`, and what the files that were read define as one text, `#define NAME "text"`,
  also from other such names. Each definition counts, except in `#if 0`, and one that makes the label right is enough. So a label written by hand
  for both systems is `asm(UNDERSCORE "cs_action_move")`, with the macro defined under `#ifdef __APPLE__`; `CS_ACTION` does it already.
- Any other name, or a definition that is not a text, stands for nothing or for the underscore: `asm(UNKNOWN "cs_action_move")` is found, and
  `asm(UNKNOWN "Action_move")` is not. A label of such names only, or of empty ones, counts as no label. A text with a backslash is not worked out:
  beside others it stands for the same as an unknown name, and alone it is never the right one.
- A call, such as `TEXT(__USER_LABEL_PREFIX__)`, stands for what an unknown name does, and may give its arguments too, as the scanner does not work out
  what it becomes: `asm(TEXT("cs_action_move"))` is found for both systems. What is in an `#ifdef` between the parts may be there or not, and what is in `#if 0` is not.
- A program may call the function by two names that give the same symbol, such as `CS_ACTION(move);` in the header and
  `void cs_action_move(void) {}` in a C source: when one is right and defined, it is found, and nothing is created.
  A label on another declaration of `cs_action_move`, in the same file or in one that includes it, directly or by another file that was read, takes its
  symbol away, unless one of them is right. So does `CS_ACTION(cs_action_move);`, which gives it the symbol `cs_action_cs_action_move`. When `move` is missing and another name is
  defined with the label of the other system, or `cs_action_move` with the one of another name, this is the reason, and nothing is created.
- With `--system linux`, the answers are those from before 1.10 of BEHAVIOR, except for four points: a label of the other system, a label in several parts
  or made of a name, a function under two names, a label of another name.
- For macOS, `asm("_move")` is the old form of `move`, unless the program itself calls the function `_move`.
- `answers/linux.*` and `answers/macos.*` have the labels of one system. On each system, the first loads and the second is refused, or the other way round.
  Those of `answers/relabelled*` have a label of another name, in the header or in the source, and are refused everywhere. `answers/right_beside.*` has the macro too, and loads.

**What the scanner does not see**, since it does not compile the file:

- functions that come from another macro than `CS_ACTION` and `CS_EVALUATION`, or whose name is in parentheses: `void (f)(void);`. They would be created again;
- any file but those of `path` and `sources`: a function defined there would be defined again, and the link would fail;
- the value of conditions, except `#if 0`: a function in `#ifdef X` counts as present, whatever `X` is;
- parameters and return types: `void f(int)` counts as `f`;
- a label whose `asm` comes from a macro: `void f(void) LABEL("cs_action_f");`. The function then counts as one without a label;
- whether a whole `asm(...)` under a condition is compiled: it counts as written. `void cs_action_move(void)`, then `asm("cs_action_move")` in an
  `#ifdef __linux__`, is told `label of another system` for macOS, though it loads there. In the same way, `asm("csAction_move")` in an `#ifdef LEGACY`, or on a
  declaration there, is told `label of another name`, even when `LEGACY` is not defined, and even when the `#else` has the function without a label. Only a right label in another branch, or the macro, silences it;
- what gives a label its text otherwise than by the names that the files define: `asm("\x63s_action_move")` and `asm("cs_" TEXT(action_move))` are right for the compiler, and are
  told `label of another name`;
- a label that only a file which is not read shows to the source: `void cs_action_move(void) {}` in C, after an `#include` of such a file, is found;
- which of two labels of one function wins, when one is right: it is found. clang refuses such code, GCC takes the first label in C and the last one in C++;
- the namespace of a second name: with `CS_ACTION(move);` and `namespace n { void go() asm("cs_action_move"); }`, a `go` defined in any namespace, or outside of any,
  counts as the definition of `n::go`;
- the order of a label and of the definition: a label written after the definition counts, though the compiler ignores it (GCC takes it for a function of C++);
- braces opened in one branch of `#if` and in the other too: the file is refused.

**The conversion.** `--convert` replaces the declarator of each function of the machine in the old form, declaration or definition,
with its macro. It works on the place of the tokens in the text, so every other byte stays: comments, spaces, bodies, newlines.
The files of `path` and `sources` are replaced together, as above, and `--check` is answered again on the result.
It is the conversion from before 1.10, on the labels as they are joined: it only leaves alone what has the label of another system or of another name.

- What it accepts is strict: `[extern ["C"]] void|int name([void]) [asm("name")]`, with `asm("_name")` too for macOS, then `;` or `{`.
  The words before the type are kept, as the macro may follow them. Anything else is refused with its line, and no file changes, as a
  macro would lose what it says: `static`, `inline`, attributes, `noexcept`, parameters, another type, a comment inside, several names in one declaration,
  a label on another name or in several parts.
- Declarations in a condition or in a namespace are converted, as each has the plain name whatever is compiled.
- A `static` function with the name of one that the library already finds elsewhere is another function, and is left alone.
- A function that has the label of the other system or of another name, in any file, is left alone, all its declarations and its definitions, and the others are converted.
- It does not see what the scanner does not see: a file listed nowhere that declares the same function (the compiler then refuses to
  mix both forms, or the function has two symbols), definitions such as `void Robot::move()`, which are other functions, functions
  that come from macros, and the branch of `#if 0`.
- A function that was called before its declaration in the same file must be moved by hand for clang, see above.
