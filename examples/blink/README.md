# Blink

A light, as a machine with three states. It is the same machine in C and in Python.

| State | Action | What it does |
|---|---|---|
| 1 | `warmUp` | Waits 0.1 s. It repeats itself until `isWarm`, after 3 times. |
| 2 | `blink` | Waits 0.02 s. It repeats itself until `blinkedEnough`, after 100 times. |
| 3 | `switchOff` | Prints a message. Then the machine ends. |

The program loads `blink.json`, records the run, and saves it in `blink.trace.jsonl`. It takes a little more than 2 seconds, and prints:

```
off after 100 blinks
```

The commands below start at the root of the repository.

## In Python

Nothing to install or to build. Python 3.10 or later is needed.

```console
cd examples/blink/python
PYTHONPATH=../../../python python3 run.py
```

`blink.py` holds the functions of the machine, `run.py` runs it.

## In C

With the library built in `build/`, and not installed:

```console
cmake -B build && cmake --build build
cd examples/blink/c
gcc main.c blink.c -o blink -I../../../project/cs/include -L../../../build/project/cs -lCorState -rdynamic
LD_LIBRARY_PATH=../../../build/project/cs ./blink
```

On macOS, the last line is `DYLD_LIBRARY_PATH=../../../build/project/cs ./blink`.

With the library installed, `gcc main.c blink.c -o blink -lCorState -rdynamic` is enough (on macOS, add `-Wl,-rpath,/usr/local/lib`, with
the folder where it is installed), or CMake:

```console
cd examples/blink/c
cmake -B build && cmake --build build
./build/blink
```

`blink.h` and `blink.c` hold the functions of the machine, `main.c` runs it. `-rdynamic` lets the library find them by their names.
The sources are also valid C++: `g++ -x c++` instead of `gcc` compiles them.

To see whether the machine will find its functions, without running it, from `examples/blink/c` after the build above:

```console
../../../build/project/tools/cs_generate --check blink.json
```

It prints nothing when they are all there.

## The trace

`blink.trace.jsonl` has a first line for the machine, then six lines for the 105 steps. The times are in microseconds, and yours will
differ a little:

```json
{"t": 1, "events": [{"start": true}, {"transition": 0}, {"enter": 1}]}
{"t": 100064, "events": [{"transition": 2}, {"enter": 1}], "count": 2, "last": 200126, "shortest": 100062, "longest": 100062}
{"t": 300189, "events": [{"transition": 1}, {"enter": 2}]}
{"t": 320249, "events": [{"transition": 4}, {"enter": 2}], "count": 99, "last": 2285620, "shortest": 20043, "longest": 20065}
{"t": 2305681, "events": [{"transition": 3}, {"enter": 3}]}
{"t": 2305694, "events": [{"transition": 5}, {"end": true}]}
```

- The state 1 is entered, then repeated twice.
- The state 2 is entered, then repeated 99 times. These steps are the same, so they share one line. `count` tells how many they are,
  `shortest` and `longest` the time between two of them.
- The state 3 is entered, and the machine ends.

## Replay it in the designer

1. Open the folder `examples/blink/python` or `examples/blink/c` in VS Code, with the CorState extension.
2. Open `blink.json` with the CorState designer.
3. Click **Replay…**. It proposes `blink.trace.jsonl`.
4. Press Space to play, or the Right arrow to go to the next step.

The active state has a thick frame. The self-loop of the state 2 shows `× 99`.

## Watch it live

A second program, `run_live.py` in Python and `main_live.c` in C, runs the same machine with 500 blinks, in a little more than 10 seconds. Meanwhile, a
thread saves the trace every 0.1 s. In Python:

```console
cd examples/blink/python
PYTHONPATH=../../../python python3 run_live.py
```

In C, with the library built in `build/`, and not installed:

```console
cd examples/blink/c
gcc main_live.c blink.c -o blink_live -I../../../project/cs/include -L../../../build/project/cs -lCorState -rdynamic -pthread
LD_LIBRARY_PATH=../../../build/project/cs ./blink_live
```

On macOS, the last line is `DYLD_LIBRARY_PATH=../../../build/project/cs ./blink_live`.

With CMake and the library installed, it is `./build/blink_live`.

1. Open `blink.json` with the CorState designer, version 0.6.0 or later.
2. Start the program, click **Replay…**, and turn on **Follow**.

The active state moves as the machine runs, and the counter of the state 2 grows up to `× 499`. When the machine has ended, the designer says so.

- What you see is late by the time between two saves, 0.1 s here.
- Each save writes the whole file again, so its cost grows with what is recorded, up to the room of the trace: less than 1 MB for
  10,000 events. Here the file has six lines, as equal steps share one.
- The machine never waits for a save. A save that fails is told once, and the machine goes on.
- The C program uses POSIX threads, as the library is for Linux and macOS. On Windows, use WSL.
