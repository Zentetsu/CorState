# CorState
Lightweight and versatile State Machine library, for programs in C and in C++

### Features
* State Machine implementation
* Load structure from JSON file
* GUI editor

### Ongoing
* Documentation

### Future improvement
* Petry Net implementation

### Status
Version 2 of the C library is a rewrite, with a new API. See [docs/BEHAVIOR.md](docs/BEHAVIOR.md) for what a machine does and
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the code is organized.

### Building process

```console
> cmake -B build # CONDA ENV add: -DCMAKE_INSTALL_PREFIX=$CONDA_PREFIX
> cmake --build build && cmake --install build
```
Add ``-DBUILD_TESTS=ON`` for the tests, and ``-DBUILD_TOOLS=OFF`` to leave out the command `generateStateMachine`.

### Use case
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

#### Load a machine from a file, in C
```c
#include <corstate/corstate.h>
#include <stdio.h>

void move(void) { puts("move"); }
int always(void) { return 1; }

int main(void) {
    StateMachine* sm = csCreateStateMachine("robot");

    if (csLoadJSONFile(sm, "robot.json", false) != CS_ERR_OK) {
        fprintf(stderr, "%s\n", csGetError(sm)->m_message);
        csFreeStateMachine(&sm);
        return 1;
    }

    CsStatus status = CS_STATUS_RUNNING;
    while (status == CS_STATUS_RUNNING) {
        status = csStep(sm);
    }

    if (status == CS_STATUS_ERROR) {
        fprintf(stderr, "%s\n", csGetError(sm)->m_message);
    }

    csFreeStateMachine(&sm);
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
The library finds `move` and `always` by their names, with `dlsym`. So these functions must not be `static`, and the program
must export its symbols: the CMake target arranges it, otherwise pass `-rdynamic` when linking. A function that is not found
is a refusal, and the message lists them all.

`csStart(sm)` makes all the steps in one call. `csStop(sm)` ends the machine from another thread, from a signal handler or
from an action: the function that is running finishes, and nothing more is called. A request is never lost: made while the
machine does not run, it ends the next start.

#### The same in C++
A C++ compiler changes the name of a function, and `dlsym` looks for the plain one. Give it back in one of these two ways, a
label or `extern "C"`. A function that keeps its C++ name is refused as missing. `robot.json` is the file above.
```cpp
#include <corstate/corstate.h>

#include <iostream>

void move() asm("move");

extern "C" {
int always();
}

void move() { std::cout << "move" << std::endl; }
int always() { return 1; }

int main() {
    StateMachine* sm = csCreateStateMachine("robot");

    if (csLoadJSONFile(sm, "robot.json", false) != CS_ERR_OK) {
        std::cerr << csGetError(sm)->m_message << std::endl;
        csFreeStateMachine(&sm);
        return 1;
    }

    CsStatus status = CS_STATUS_RUNNING;
    while (status == CS_STATUS_RUNNING) {
        status = csStep(sm);
    }

    if (status == CS_STATUS_ERROR) {
        std::cerr << csGetError(sm)->m_message << std::endl;
    }

    csFreeStateMachine(&sm);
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
    StateMachine* sm = csCreateStateMachine("robot");
    State* state = csCreateState(1);
    Transition* first = csCreateTransition(0);
    Transition* last = csCreateTransition(1);

    csSetStName(state, "move");
    csSetStAction(state, move);
    csSetTrInOutID(first, CS_INITIAL, 1);
    csSetEvaluation(first, always);
    csSetTrInOutID(last, 1, CS_FINAL);
    csSetEvaluation(last, always);

    csAddState(sm, state);
    csAddTransition(sm, first);
    csAddTransition(sm, last);

    if (csCheckStateMachineIntegrity(sm, false) != CS_ERR_OK || csStart(sm) != CS_STATUS_FINISHED) {
        fprintf(stderr, "%s\n", csGetError(sm)->m_message);
    }

    csFreeStateMachine(&sm);
    return 0;
}
```
The machine owns what is added to it. It must be checked before it runs, and again after any change. These functions can be
`static`, and need no plain name in C++: nothing looks for their names.

#### Create the missing functions
When a machine names functions that your code does not have yet, `generateStateMachine` creates them. Run it from the folder of
your project after changing the machine; loading a machine never writes anything.
```console
> generateStateMachine robot.json          # creates them
> generateStateMachine --check robot.json  # tells whether the machine will find its functions, and writes nothing
```
The key `path` of the machine gives the header and the source, from the current folder: `"path": ["robot.hpp", "robot.cpp"]`.
They are in C++ when one of them ends with `.cpp`, `.cc`, `.cxx`, `.hpp`, `.hh` or `.hxx`, and in C otherwise.

| | C | C++ |
|---|---|---|
| Header | `void readConfig(void);` | `void readConfig() asm("readConfig");` |
| | `int validConfig(void);` | `int validConfig() asm("validConfig");` |
| Source | `void readConfig(void) {}` | `void readConfig() {}` |
| | `int validConfig(void) { return 0; }` | `int validConfig() { return 0; }` |

Only these two files are read: a function that you define in a third one would be created again. What they contain is never
changed: functions are added after those that follow the comments `/* STATE DEFINITION */` and
`/* TRANSITION DEFINITION */`, or at the end of a file without them. An evaluation that you have not written yet is false, so
the machine stops there with an error instead of running on. Of the variables of the machine, only those whose type is certain
are created: `true` and `false`, and a text in C++.

`--check` prints one line for each function that would not be found when the machine is loaded: its name, a tab, and the
reason.
```console
> generateStateMachine --check robot.json
cleanTracker	missing
readConfig	static
initCamera	needs extern "C" or an asm label
```

| Reason | Meaning |
|---|---|
| `missing` | the command can create it |
| `declared but not defined` | the source declares it, and neither file defines it |
| `static` | only its own file can use it |
| `inline` | the compiler does not have to create it |
| `needs extern "C" or an asm label` | C++ gives it another name |

The command creates the missing ones only. The others are your code: it names them on the error output, and changes nothing.

| Exit code | Meaning |
|---|---|
| 0 | every function is there, or was created |
| 1 | the machine would not load: functions listed by `--check`, or left to you after the creation |
| 2 | wrong command line |
| 3 | the machine file cannot be read, or is refused |
| 4 | the header or the source cannot be read, completed or written |

### More
[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](http://www.gnu.org/licenses/gpl-3.0)