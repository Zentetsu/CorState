# CorState

[![PyPI version](https://img.shields.io/pypi/v/CorState?include_prereleases&label=PyPI)](https://pypi.org/project/CorState/)
[![Downloads](https://img.shields.io/pypi/dm/CorState?label=downloads)](https://pypi.org/project/CorState/)
[![Tests](https://github.com/Zentetsu/CorState/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/Zentetsu/CorState/actions/workflows/ci.yml)
[![Python](https://img.shields.io/badge/Python-3.10_--_3.14-blue.svg)](https://www.python.org/downloads/)
![Platforms](https://img.shields.io/badge/Linux_|_macOS-lightgrey.svg)
[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](http://www.gnu.org/licenses/gpl-3.0)

State machines described in a JSON file, for programs in C, in C++ and in Python.

A machine has states, each with an action, and transitions, each with an evaluation that says whether it can be taken. They are drawn
or written in a JSON file that names functions of your program: CorState loads the file, finds the functions, and runs the machine, all at once
or step by step inside your own loop. The C library and the Python package follow the same rules and pass the same tests.

Linux and macOS. C11, C++11 or later, Python 3.10 or later.

> **Version 2 is a rewrite**, with a new API. If you used the C library 1.0 or the Python package 0.1, see
> [what to change](docs/MIGRATION.md#from-the-1x-version).

[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](http://www.gnu.org/licenses/gpl-3.0)

### Features
* A machine is loaded from a JSON file, or built by hand
* States that contain an inner machine, at any depth, and transitions that interrupt it
* One step at a time, or all the steps in one call; a stop can be asked from another thread or from a signal handler
* A wrong machine is refused when it is loaded, with the reason: a function that does not exist, an unknown state, an ID used twice...
* A machine that is blocked is an error that names the state
* In C, a step allocates no memory, opens no file and prints nothing
* Several machines in one program, also in different threads
* A run can be recorded, and saved to a file
* A command creates the functions that a machine names and that your code does not have yet
* No dependency

The CorState designer, a separate extension for VS Code, draws these machines and replays their recorded runs. It is distributed as a `.vsix` file, and
is not on the Marketplace.

### Installation
There is no package to download yet: install from a copy of this repository.

**C and C++**, with CMake 3.15 or later:
```console
> cmake -B build # CONDA ENV add: -DCMAKE_INSTALL_PREFIX=$CONDA_PREFIX
> cmake --build build && cmake --install build
```
This installs the library, its headers and the command `cs_generate`. Add ``-DBUILD_TESTS=ON`` for the tests, and ``-DBUILD_TOOLS=OFF`` to leave out the command.
The builds with sanitizers and with other compilers are described in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#build).

In the terminal of macOS (zsh), leave out the `#` and what follows it when you copy a command, or run `setopt interactivecomments` first.

**Python**:
```console
> pip install ./python
```

### In short
A tank is filled until it is full, then its valve is closed. The machine, `tank.json`:
```json
{"SM": {"path": "tank.py", "StateMachine": {
    "State": {
        "fill": {"id": 1, "action": "fill"},
        "close": {"id": 2, "action": "closeValve"}
    },
    "Transition": {
        "in": {"id": 0, "id_in": "inf", "id_out": 1, "evaluation": "always"},
        "full": {"id": 1, "id_in": 1, "id_out": 2, "evaluation": "isFull"},
        "again": {"id": 2, "id_in": 1, "id_out": 1, "evaluation": "always"},
        "out": {"id": 3, "id_in": 2, "id_out": "inf", "evaluation": "always"}
    }
}}}
```
The transitions of a state are tried in the order of the file. `again` comes last, and keeps the machine in the state 1 as long as the tank is not full.

**In C.** `path` is not read when the library loads the file.
```c
#include <corstate/corstate.h>
#include <stdio.h>

static int level = 0;

CS_ACTION(fill) { level++; }
CS_ACTION(closeValve) { printf("full at %d\n", level); }
CS_EVALUATION(isFull) { return level >= 3; }
CS_EVALUATION(always) { return 1; }

int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("tank");
    bool is_done = cs_load_json_file(sm, "tank.json", false) == CS_ERR_OK && cs_start(sm) == CS_STATUS_FINISHED;

    if (!is_done) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
    }

    cs_free_state_machine(&sm);
    return is_done ? 0 : 1;
}
```
```console
> gcc tank.c -o tank -lCorState -rdynamic
> ./tank
full at 3
```
On macOS, add `-Wl,-rpath,/usr/local/lib`, with the folder where the library is installed.

**In Python.** The functions are in the file that `path` names, `tank.py`:
```python
level = 0


def fill():
    global level
    level += 1


def closeValve():
    print("full at", level)


def isFull():
    return level >= 3


def always():
    return True
```
The program, which prints `full at 3` too:
```python
from corstate import StateMachine

machine = StateMachine("tank")
machine.load_json("tank.json")
machine.start()
```

[examples/blink](examples/blink) is another small machine to run in a minute, in C or in Python, and to replay in the designer.

### Limits
* No Windows: use WSL there.
* A state that has to wait needs a transition to itself, as `again` above. Without a transition that can be taken, the machine stops with an error.
* `cs_start` and `start()` make the steps one after the other, without any pause. For a pace of your own, call `cs_step` or `step()` in your loop.
* A machine is used by one thread at a time, except to ask it to stop and to save its trace. An action cannot run or change its own machine.
* A program in C or C++ must export its symbols, and two of its sources cannot both define an action of the same name.
* A machine file is for C and C++ or for Python: `path` names a header and a source for `cs_generate`, and one Python file for the package. Loading in C
  ignores it, which is how the example above serves both.
* What is recorded and not saved is lost if the program crashes.
* `cs_generate` reads your files without compiling them: a function made by a macro of yours, for example, is not seen.
  [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#cs_generate) lists what it does not see.
* Large machines load slowly: some seconds for 20,000 states, and more than a minute for 4,000 states inside each other. Machines of some
  hundred states are not concerned. Objects and lists nested more than 64 levels deep in a file are refused.
* The test `example_blink` fails when the path of the build folder contains a space. The library and the example itself work there.

### Documentation
* [docs/BEHAVIOR.md](docs/BEHAVIOR.md): what a machine does, the format of its file and of the trace
* [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how the C code is organized, its conventions, its builds, its limits
* [python/ARCHITECTURE.md](python/ARCHITECTURE.md): the same for the Python package, and where it differs from C
* [docs/MIGRATION.md](docs/MIGRATION.md): what to change in a program written for an older version
* [conformance/README.md](conformance/README.md): the tests shared by the two versions
* [examples/blink](examples/blink): an example in C and in Python
* [CHANGELOG.md](CHANGELOG.md): what is new
* `project/cs/include/corstate/corstate.h`: every function of the C library

### C and C++
#### Build a program
```cmake
find_package(CorState REQUIRED)
target_link_libraries(robot PRIVATE CorState::CorState)
```
C and C++ use the same library, the same header and the same functions. Without CMake, `-rdynamic` is needed to load a file
(see below):
```console
> gcc robot.c -o robot -lCorState -rdynamic
> g++ robot.cpp -o robot -lCorState -rdynamic
```
On macOS, add `-Wl,-rpath,/usr/local/lib`, with the folder where the library is installed: without it, the program does not start.

#### Load a machine from a file, in C
```c
#include <corstate/corstate.h>
#include <stdio.h>

CS_ACTION(move) { puts("move"); }
CS_EVALUATION(always) { return 1; }

int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("robot");

    if (cs_load_json_file(sm, "robot.json", false) != CS_ERR_OK) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
        cs_free_state_machine(&sm);
        return 1;
    }

    cs_status_t status = CS_STATUS_RUNNING;
    while (status == CS_STATUS_RUNNING) {
        status = cs_step(sm);
    }

    if (status == CS_STATUS_ERROR) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
    }

    cs_free_state_machine(&sm);
    return status == CS_STATUS_FINISHED ? 0 : 1;
}
```
```json
{"SM": {"StateMachine": {
    "State": {"move": {"id": 1, "action": "move", "encapsulation": false}},
    "Transition": {
        "in": {"id": 0, "id_in": "inf", "id_out": 1, "evaluation": "always"},
        "out": {"id": 1, "id_in": 1, "id_out": "inf", "evaluation": "always"}
    }
}}}
```
The file names `move` and `always`, and the two macros let the library find them. They write a function with its declaration, the
same way in C and in C++:
```c
CS_ACTION(move);                     /* in a header: void move(void) */
CS_EVALUATION(always);               /*              int always(void) */

CS_ACTION(move) { puts("move"); }    /* in a source */
CS_EVALUATION(always) { return 1; }

move();                              /* the program calls it by its plain name */
```
A function written without its macro is not found. These functions must not be `static`, and the program must export its
symbols: the CMake target arranges it, otherwise pass `-rdynamic` when linking. A function that is not found is a refusal, and the
message lists them all. To move code written before the macros, see [below](#convert-functions-written-before-the-macros).

The macros give the function the symbol `cs_action_move` or `cs_evaluation_always`. So nothing can be mistaken for it, not even a
function of the C library with the same name, and a function written by hand under this symbol is found too
(`void cs_action_move(void)`, in `extern "C"` for C++). A label gives it too, but not the same one on each system:
`void move() asm("cs_action_move");` on Linux, `void move() asm("_cs_action_move");` on macOS. Each is missing on the other system, and
[`--check`](#create-the-missing-functions) tells it. The macros are the portable way. Two sources of a program cannot both
define the action `move`: the linker refuses it.

`cs_start(sm)` makes all the steps in one call. `cs_stop(sm)` ends the machine from another thread, from a signal handler or
from an action: the function that is running finishes, and nothing more is called. A request is never lost: made while the
machine does not run, it ends the next start.

An action, an evaluation or the report handler can run another machine, but not its own: `cs_step`, `cs_start` and every function
that changes the machine do nothing there, and `cs_get_error(sm)` tells it with `CS_ERR_NESTED_CALL`.

#### The same in C++
The macros are the same. `robot.json` is the file above.
```cpp
#include <corstate/corstate.h>

#include <iostream>

CS_ACTION(move) { std::cout << "move" << std::endl; }
CS_EVALUATION(always) { return 1; }

int main() {
    cs_state_machine_t* sm = cs_create_state_machine("robot");

    if (cs_load_json_file(sm, "robot.json", false) != CS_ERR_OK) {
        std::cerr << cs_get_error(sm)->message << std::endl;
        cs_free_state_machine(&sm);
        return 1;
    }

    cs_status_t status = CS_STATUS_RUNNING;
    while (status == CS_STATUS_RUNNING) {
        status = cs_step(sm);
    }

    if (status == CS_STATUS_ERROR) {
        std::cerr << cs_get_error(sm)->message << std::endl;
    }

    cs_free_state_machine(&sm);
    return status == CS_STATUS_FINISHED ? 0 : 1;
}
```

#### Build a machine by hand
This program is valid in C and in C++.
```c
#include <corstate/corstate.h>
#include <stdio.h>

static void move(void) { puts("move"); }
static int always(void) { return 1; }

int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("robot");
    cs_state_t* state = cs_create_state(1);
    cs_transition_t* first = cs_create_transition(0);
    cs_transition_t* last = cs_create_transition(1);

    cs_set_st_name(state, "move");
    cs_set_st_action(state, move);
    cs_set_tr_in_out_id(first, CS_INITIAL, 1);
    cs_set_evaluation(first, always);
    cs_set_tr_in_out_id(last, 1, CS_FINAL);
    cs_set_evaluation(last, always);

    cs_add_state(sm, state);
    cs_add_transition(sm, first);
    cs_add_transition(sm, last);

    if (cs_check_state_machine_integrity(sm, false) != CS_ERR_OK || cs_start(sm) != CS_STATUS_FINISHED) {
        fprintf(stderr, "%s\n", cs_get_error(sm)->message);
    }

    cs_free_state_machine(&sm);
    return 0;
}
```
The machine owns what is added to it. It must be checked before it runs, and again after any change. These functions can be
`static`, and need no macro: nothing looks for their names.

#### Record a run
A machine can record what it does, and save it to a file that the designer replays on the drawing. This program is valid in C and in
C++, with the functions and the file `robot.json` above:
```c
#include <corstate/corstate.h>
#include <stdio.h>

int main(void) {
    cs_state_machine_t* sm = cs_create_state_machine("robot");

    if (cs_load_json_file(sm, "robot.json", false) != CS_ERR_OK || cs_start_trace(sm, 10000, true) != CS_ERR_OK) {
        cs_free_state_machine(&sm);
        return 1;
    }

    cs_start(sm);

    if (cs_save_trace(sm, "robot.trace.jsonl") != CS_ERR_OK) {
        fputs("the trace was not saved\n", stderr);
    }

    cs_stop_trace(sm);
    cs_free_state_machine(&sm);
    return 0;
}
```
- `cs_start_trace(sm, size, grouped)` turns the trace on, with room for `size` events, and takes 64 bytes for each. A step has 2 events
  most of the time: the transition and the state. The steps take no memory. When the room is full, the oldest steps are lost,
  and the file says how many.
- With `grouped`, a step that does the same as the one before it is only counted: a state that waits on its self-loop takes one line,
  with the number of steps and the shortest and the longest time between two of them. Without it, each step is recorded with its own
  time, for short runs.
- `cs_save_trace(sm, path)` writes what is recorded so far, and the machine goes on. It can be called at any time, from an action or from another
  thread, but not from a signal handler. The steps never wait for it. On an error the file that was there does not change, and only the
  value returned tells it, not `cs_get_error`.
- `cs_stop_trace(sm)` turns the trace off and forgets it, as freeing the machine does.

**What is not saved is lost if the program crashes.** Save from time to time, for example in another thread, when that matters. Starting
the machine again goes on in the same trace; changing it, or loading, empties the trace. The file has one JSON object per line, first the machine
and then the steps, with times in microseconds. [docs/BEHAVIOR.md](docs/BEHAVIOR.md#the-trace-file) describes it.

#### Create the missing functions
When a machine names functions that your code does not have yet, `cs_generate` creates them. Run it from the folder of
your project after changing the machine; loading a machine never writes anything.
```console
> cs_generate robot.json          # creates them
> cs_generate --check robot.json  # tells whether the machine will find its functions, and writes nothing
> cs_generate --convert robot.json  # rewrites functions of before the macros, see below
```
The key `path` of the machine gives the header and the source, from the current folder: `"path": ["robot.hpp", "robot.cpp"]`.
The first must end with `.h`, `.hpp`, `.hh` or `.hxx`, the second with `.c`, `.cpp`, `.cc` or `.cxx`. A path that leaves the current
folder, also through a link, is refused: a machine that you received could name any file. If you trust it, add `--allow-outside`.
They are in C++ when one of them ends with `.cpp`, `.cc`, `.cxx`, `.hpp`, `.hh` or `.hxx`, and in C otherwise.

**The system.** A label written by hand, such as `asm("cs_action_move")`, is right for one system only. The command judges it for the
system that it runs on. If the code is for the other one, add `--system linux` or `--system macos`, with any of the three uses; any other value is
an error of the command line. So if you write on a Mac the code of a robot that runs Linux:
```console
> cs_generate --check --system linux robot.json
```
Nothing else depends on it: the command writes the macros, which are the same on every system. To write one label for both by hand, put the
underscore in a macro, or better use `CS_ACTION` and `CS_EVALUATION`, which do it for you:
```c
#ifdef __APPLE__
#define UNDERSCORE "_"
#else
#define UNDERSCORE ""
#endif

void move(void) asm(UNDERSCORE "cs_action_move");
```

| | C and C++ |
|---|---|
| Header | `CS_ACTION(readConfig);` |
| | `CS_EVALUATION(validConfig);` |
| Source | `CS_ACTION(readConfig) {}` |
| | `CS_EVALUATION(validConfig) { return 0; }` |

The `#include` lines that this code needs are added when they are missing.

What these files contain is never changed: functions are added after those that follow the comments `/* STATE DEFINITION */` and
`/* TRANSITION DEFINITION */`, or at the end of a file without them. An evaluation that you have not written yet is false, so
the machine stops there with an error instead of running on.

**Functions in other files.** Only the two files of `path` are read, so a function that you define elsewhere would be created again.
List the other files that contain some, headers or sources, in the key `sources`, next to `path`:
```json
{"SM": {"path": ["robot.hpp", "robot.cpp"], "sources": ["src/camera.cpp", "src/wheels.c"], "StateMachine": {}}}
```
A function or a variable of one of them is there: it is not created, and `--check` looks at it as at the others. These files are only
read, except by `--convert`. The key follows the rules of `path`: only headers and sources, in the current folder unless you add
`--allow-outside`, each file once. Loading ignores it.

**Variables.** Those of the key `Variable` that no file has yet are created with the type of their value: `extern double speed;` in the
header, `double speed = 0.5;` in the source. After that, the value is the one of your code: the machine file is not read again for it.

| Value in the file | C | C++ |
|---|---|---|
| `true`, `false` | `bool` | `bool` |
| a whole number that fits an `int`, also written `1.0` or `1e2` | `int` | `int` |
| a number that is not whole | `double` | `double` |
| a text | `const char*` | `std::string` |
| a larger number, a list, an object, `null` | left to you, with a note | the same |

`--check` prints one line for each function that would not be found when the machine is loaded: its name, a tab, and the
reason.
```console
> cs_generate --check robot.json
cleanTracker	missing
readConfig	static
initCamera	old form
speed	variable
```

| Reason | Meaning |
|---|---|
| `missing` | the command can create it |
| `old form` | the function has only its plain name, as before the macros: `void f(void);`, `extern "C" void f();` or `void f() asm("f");`, and for macOS also `void f() asm("_f");` |
| `label of another system` | its label, written by hand, is the right one for the other system only: `asm("cs_action_f")` when the code is for macOS, or `asm("_cs_action_f")` when it is for Linux. The command leaves it to you |
| `label of another name` | written by hand as `cs_action_f`, with a label that gives it another symbol on every system: `void cs_action_f(void) asm("csAction_f");`. Write the right label, or none. The command leaves it to you |
| `wrong macro` | an action written with `CS_EVALUATION`, or an evaluation with `CS_ACTION` |
| `declared but not defined` | a source declares it, and no file defines it |
| `static` | only its own file can use it |
| `inline` | the compiler does not have to create it |
| `needs extern "C" or an asm label` | written by hand as `cs_action_f` in C++, which gives it another symbol |

The command creates the missing ones only. The others are your code: it names them on the error output, and changes nothing. When the
reason comes from a file of `sources`, a message there names this file.

The word `variable` is not a reason: it follows the functions, for each variable that no file has. Loading does not need the variables, so
they never change the exit code. One that is left to you stays in this list until you write it. A name that no variable can have, such
as `my speed`, `int` or the one of a function of the machine, is only told on the error output.

| Exit code | Meaning |
|---|---|
| 0 | every function is there, or was created or converted |
| 1 | the machine would not load: functions listed by `--check`, or left to you after the creation or the conversion |
| 2 | wrong command line |
| 3 | the machine file cannot be read, or is refused, also for its `path` or its `sources` |
| 4 | a header or a source cannot be read, completed, converted or written, or a file of `sources` does not exist: nothing changed |

#### Convert functions written before the macros
`--convert` rewrites the functions that the machine names, in the files of `path` and of `sources`, and only those. Look at the changes first:
```console
> cs_generate --convert --dry-run robot.json  # prints a diff, and writes nothing
> cs_generate --convert robot.json
```
```diff
 /* STATE DEFINITION */
-void readConfig() asm("readConfig");
+CS_ACTION(readConfig);
```
```diff
-void readConfig() {
+CS_ACTION(readConfig) {
     std::cout << "read" << std::endl;
 }
```
Nothing else changes, except `#include <corstate/corstate.h>`, added when it is missing. Converting again does nothing, and a
function that does not exist is not created. When a macro cannot say what a line says (`static`, an attribute, another type than
`void` or `int`, a comment inside the declaration...), the message gives the file and the line, and no file is changed. A function that has
the label of another system or of another name is left as it is, and does not prevent the others from being converted.

### Python
The package is in [python/](python), for Python 3.10 and later, without any dependency. It runs the same machines as the C library, and passes
the same tests. [python/ARCHITECTURE.md](python/ARCHITECTURE.md) tells how it is organized, and where it differs from C.

#### Load a machine from a file, in Python
```python
from corstate import StateMachine, Status

machine = StateMachine("robot")
machine.load_json("robot.json")

while machine.step() is Status.RUNNING:
    pass

print(machine.get_error().message or "finished")
```
The key `path` of the machine names the Python file that holds the functions, from the current folder: `"path": "robot.py"`.
```python
def move():
    print("move")


def always():
    return True
```
This file is imported once: your program gets the same functions and the same variables with `import robot`. A name that is missing,
or that cannot be called, is a refusal, and the message lists them all. Loading never writes anything.

- `machine.start()` makes all the steps in one call, and raises `SMBlockedError` when no transition is possible.
- `machine.step()` makes one step, and returns `Status.RUNNING`, `Status.FINISHED` or `Status.ERROR`. `machine.get_error()` gives the `code`,
  the `state_id` and the `message`.
- `machine.stop()` ends the machine from another thread, from a signal handler or from an action, as `cs_stop` does.
- `machine.set_report_handler(handler)` calls `handler(machine, event)` for each transition, state entered, inner machine finished, end and error.
- `machine.load_json(path, strict=True)` wants exactly one final transition.
- An exception raised by one of your functions reaches the caller of `step()` or `start()`. The machine is then in error, and can be started again.
- An action, an evaluation or the handler can run another machine, but not its own: this raises `SMNestedCallError`.

Every exception of the package is a `corstate.SMError`, with the same three values as `get_error()`. The codes are those of C.

#### Build a machine by hand, in Python
```python
from corstate import FINAL, INITIAL, State, StateMachine, Transition

state = State(1)
state.set_name("move")
state.add_action(lambda: print("move"))

first = Transition(0)
first.set_in_out_id(INITIAL, 1)
first.add_evaluation(lambda: True)

last = Transition(1)
last.set_in_out_id(1, FINAL)
last.add_evaluation(lambda: True)

machine = StateMachine("robot")
machine.add_state(state)
machine.add_transition(first)
machine.add_transition(last)
machine.start()
```

#### Create the missing functions, in Python
```console
> python3 -m corstate.generate robot.json          # creates them
> python3 -m corstate.generate --check robot.json  # tells whether the machine will find its functions, and writes nothing
```
It is the counterpart of [`cs_generate`](#create-the-missing-functions), with the same exit codes and the same option
`--allow-outside`. The functions are added at the end of the file, or before `if __name__ == "__main__":`; the rest of the file does not
change. An action does nothing, and an evaluation returns `False`, so the machine stops there with an error instead of running on.

To keep functions in other files, import them in the Python file of the machine (`from camera import look`): an imported name is
present, for loading and for the command. The key `sources` is for C and C++ only, and Python ignores it.

The command also creates the variables of the machine that the file does not have yet, with their value, and never changes them
afterwards. Only the value of a number counts: `1.0` is written `1`.

`--check` prints one line for each function that would not be found: its name, a tab, and `missing`, or `not callable` when the
name is given to something else. It then lists the missing variables, as `name<TAB>variable`; they do not change its exit code, since
loading does not need them. The Python file is read but not run, so an exception that it raises when it is imported is not seen.

#### Record a run, in Python
A machine can record what it does, for the designer to replay it on the drawing: call `machine.start_trace(10000)` before the run, with
the number of events to keep, and `machine.save_trace("robot.trace.jsonl")` when you want the file. When the room is used up the oldest
steps are dropped, so the end of the run is always kept. Equal steps in a row are counted together, unless you give `grouped=False`.

`save_trace` can be called at any time, also from an action or from another thread, and a step never waits for it. If the file cannot be
written it raises `SMFileError`, which does not stop the machine unless an action lets it through. Put it in a `finally` to keep the
trace of a run that is blocked or raises.

#### From version 0.1
- A machine that is blocked raises an exception in `start()`, instead of printing `ERROR`.
- The package is imported as `corstate`, and its methods are in `snake_case`: `load_json` instead of `loadJSON`. [docs/MIGRATION.md](docs/MIGRATION.md#python-01-to-20) lists the names.
- `load_json` no longer creates the missing functions: use the command above.
- Leaving a state before its inner machine has finished needs `"interrupt": true` on the transition, or `set_interrupt(True)`.
- [docs/MIGRATION.md](docs/MIGRATION.md#from-the-1x-version) gives the whole list of what changes.

### License
GPL-3.0-only: see [LICENSE](LICENSE).

The C library and `cs_generate` contain [cJSON](https://github.com/DaveGamble/cJSON) 1.7.19, under the MIT license: see
[project/cs/src/vendor/cjson/LICENSE](project/cs/src/vendor/cjson/LICENSE). The Python package does not contain it.
