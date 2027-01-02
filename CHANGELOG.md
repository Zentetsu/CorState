# Changelog

## 2.0.0 (unreleased)

A rewrite of the C library 1.0 and of the Python package 0.1, which now follow the same rules, written in [docs/BEHAVIOR.md](docs/BEHAVIOR.md), and pass
the same tests. [docs/MIGRATION.md](docs/MIGRATION.md#from-the-1x-version) tells what to change in a program and in a machine file.

### New
- Machines that run one step at a time: `cs_step`, `step()`.
- Inner machines at any depth, with the keys `interrupt` and `parent`.
- Several final transitions, or none, and an option `strict` for exactly one.
- Errors that carry a code, a message and the blocked state, and a function that receives what the machine does.
- A stop asked from another thread, from a signal handler or from an action.
- The trace of a run, saved to a file that the designer replays.
- `cs_generate`, which replaces `generateStateMachine`: it checks, creates and converts the functions of a machine. `python3 -m corstate.generate` checks and creates
  those of a Python file.
- `cs_generate --check` tells `label of another name` for a function written by hand as `cs_action_x` whose label gives it another symbol, such as `asm("csAction_x")`.
- C++, with the same header and the same functions as C.
- Tests of both versions on Linux and on macOS.
- An example, `examples/blink`.

### Changed
- The functions of the C library start with `cs_`, and the names of the Python package are in `snake_case`. The package is imported as `corstate`.
- The functions that a machine names are written with `CS_ACTION` and `CS_EVALUATION` in C and in C++.
- A transition that leaves an encapsulating state waits for the end of its inner machine, unless it is an interrupt.
- A machine file is strict JSON, and is refused with the reason when it is wrong or when a function is missing. Loading never writes in your files.
- The license is GPL-3.0-only.

### Removed
- json-c: the C library has no dependency.
- The lists and the dictionaries of the C library, from its public functions.
