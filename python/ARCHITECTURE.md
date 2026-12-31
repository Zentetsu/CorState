# CorState — Python Architecture

How the Python package is organized. [docs/BEHAVIOR.md](../docs/BEHAVIOR.md) says **what** a machine does, and
[docs/ARCHITECTURE.md](../docs/ARCHITECTURE.md) describes the C library, which is the main version. The modules are cut in the same
way, but this code is written from the rules and not from the C code: the two versions check each other.

Pure Python, 3.10 and later, standard library only.

---

## Modules

A module may import only those of the layers **below** it. `tests/test_layers.py` checks this table.

| Layer | Module | Implements | Responsibility | In C |
|---|---|---|---|---|
| 0 | `corstate_error.py` | D1, B13, B14 | Codes, error detail, exceptions. | `error.h` |
| 0 | `types.py` | B2, B17 | IDs, `Status`, `Event`. | `types.h` |
| 1 | `content.py` | *File format* | The text of a file: strict JSON, keys written twice, place of a problem. | content |
| 1 | `lookup.py` | B13, B19 | Name of a function → the function, in the Python file of the user. The only module that imports it. | lookup |
| 2 | `state.py` | B3 | One state and its action; its values in a file. | state |
| 2 | `transition.py` | B6, D2 | One transition and its evaluation; its values in a file. | transition |
| 3 | `definition.py` | B4 | The states and the transitions of a machine, in order. | state_machine |
| 2 | `trace.py` | T1–T12 | What a run did, step by step, and the file that the designer replays. | trace |
| 3 | `report.py` | D1, B17, T3 | The last error; the events given to the trace and to the handler. | report |
| 3 | `parents.py` | B11, *File format* | Parents worked out from the transitions; questions about nesting. | parents |
| 4 | `integrity.py` | B13, B14, D3 | Every check of a machine, and the tables that the steps read. | integrity |
| 5 | `engine.py` | B1–B12, B15, B16, B22, D1, D2 | The step; restart and stop. | engine |
| 5 | `loader.py` | B13, B14, B20 | JSON file → states and transitions. | loader |
| 6 | `state_machine.py` | all, B21 | The public class. It hands each call over, and refuses those made from inside a step. | `corstate.h` |
| 1 | `user_file.py` | B20 | The Python file of the user, read without running it, and completed. For the command only. | scanner, text_file |
| 6 | `generate.py` | B20 | The command. | generator, main |

---

## How it works

- **Each run is checked.** The first step after a load, a change or a restart checks the definition again and builds the tables of
  the steps (`integrity.Structure`). So a machine built by hand can be started at once, as with the first versions of the package.
  Adding or removing something puts the machine back at its beginning.
- **The user's code is imported last.** `load_json` reads the file and checks the definition, then imports the Python file, then looks
  for the functions. A machine that is wrong runs nothing.
- **One module for one file.** The Python file is imported once in the program, under its usual name, so that `import robot`
  gives the program the same variables as the machine. A file that the program already imported is used as it is, also when it is
  the main program. When its usual name belongs to another module, its path is its name. Its folder is added at the end of `sys.path`.
- **A refusal leaves nothing.** A file that was imported for a refused machine is forgotten, with the folder it added to
  `sys.path`. The modules that it imported itself stay, as after any `import`. A lock is held meanwhile: do not wait, while a file is imported,
  for another thread that loads a machine.
- **Loading writes nothing**, not even the compiled form of the Python file. The modules that this file imports are ordinary imports,
  and Python keeps their compiled form as usual.
- **Stop is one assignment**, without lock, so a signal handler can do it. The step looks at it before each call and before it returns.
- **The command never runs the Python file**: it reads its statements with `ast`. When a name depends on a condition, on a call or on `import *`,
  it warns instead of guessing. It does not see an exception raised by the import, nor names given through `globals()` or `exec()`.
- **Functions in other files are imported.** A name that the Python file imports, as in `from camera import look`, is present for the
  machine and for the command. The key `sources`, which lists more C and C++ files, is ignored whatever its value, as every key that
  the rules do not name.
- **Variables are created once.** The command creates a variable of `Variable` that the file does not have, with its value; later the
  Python file is the truth. A whole number is an `int` whatever its spelling (`1.0` gives `1`), any other one a `float`. `--check` lists the missing ones after the functions, as `name<TAB>variable`, and its exit code does not
  depend on them: loading does not need them.
- **The trace never makes a step wait.** The thread that steps and a thread that saves share no lock. An entry never changes, it is
  only replaced, and each one knows how many steps came before it: a save copies the entries, again if a step changed them
  meanwhile, and so finds the machine between two steps. A step is added when it is complete, also when an exception ends it (B22).
- **A trace that cannot be saved does not stop the machine**, and `get_error()` does not tell it. In an action, an exception of
  `save_trace` that is not caught is an exception of this action like any other, and the machine is then in error (B22).
- **A change of the machine empties the trace at once** (T9): adding, removing, loading. A call that is refused and a check empty
  nothing. A change made through a state or a transition that is already in the machine, as with `set_in_out_id` or `set_parent`, is
  only seen by the next check, which then empties the trace. The first line of the file describes the machine as a check last
  accepted it: when it changed since, or was never accepted, the two lists are empty and there is no step.
- **Two files written at once**, or two commands that complete the same file together, are not handled.

A trace, from the start to the file, also when the machine is blocked or raises:

```python
machine = StateMachine("robot")
machine.load_json("robot.json")
machine.start_trace(10000)
try:
    machine.start()
finally:
    machine.save_trace("robot.trace.jsonl")
```

---

## Differences from C, on purpose

| Subject | C | Python |
|---|---|---|
| Refusal to load or to check | error code | exception, which carries the same code |
| Blocked machine | `cs_start` returns `CS_STATUS_ERROR` | `start()` raises `SMBlockedError` (B22); `step()` returns `Status.ERROR` |
| Call from inside a step (B21) | does nothing, returns an error | does nothing, raises `SMNestedCallError`. An action that does not catch it raises it in turn (B22) |
| Exception in an action, an evaluation or the handler | does not exist | B22, with the code `EXCEPTION` (0x4F0). It is not reported as an event, since nothing more is called. A stop request that waits is kept |
| Machine that was not checked | `CS_ERR_NOT_CHECKED` | checked by its first step |
| Functions named by a file | symbols of the program, with a prefix | names of the Python file `path`, without prefix (B13) |
| `path` | read by the command only | read by `load_json` too: one `.py`. A machine file is therefore for C or for Python, not for both |
| Python file that raises when it is imported | does not exist | `SMModuleError`, code `MODULE_NOT_IMPORTED` (0x2F0) |
| No state, no parent | `CS_NO_ID` | `None` |
| Trace | its memory is reserved by `cs_start_trace` | at most `size` events are kept, their memory is taken as they come |
| Trace of an exception (B22) | does not exist | an `error` event with the code `EXCEPTION` |
| Report handler | receives `user_data` | does not: a function can hold what it needs |
| Same state in two machines | refused, as a machine owns and frees its states | allowed; twice in one machine is refused |
| Removing what does not exist | nothing | `KeyError`, as before |
| Memory (B18), `CS_ERR_NO_MEMORY` | guaranteed | no such guarantee |
| More code files | listed by `sources` | imported by the Python file |
| Variable that is a list, an object or `null` | left to the user | created |
| Command | `--convert`, seven reasons | no `--convert`; the reasons are `missing` and `not callable`. A missing variable is listed apart in both, with the word `variable` |

---

## Conventions

Those of the C code, for Python: psioniq header; the names of PEP 8, that is modules, functions, methods, parameters and
variables in `snake_case`, with acronyms in lower case (`load_json`), classes in `CamelCase`, constants in `UPPER_CASE`; private
attributes and methods, with one underscore before their name; a docstring on each class and function, with `Args`, `Returns` and
`Raises`; no comment in a body. `python3 scripts/check_conventions.py` checks them for the whole repository, with [ruff](https://docs.astral.sh/ruff/) for
the format, for the names and for frequent mistakes (`pip install ruff`; its settings are in `pyproject.toml`).

---

## Tests

```console
> cd python && python3 -m unittest discover           # the package; pytest runs them too
> python3 conformance/run.py python                   # from the root: the cases shared with C
> python3 conformance/differential.py                 # random machines, compared with the model of the rules
> python3 conformance/differential.py --texts         # random files, JSON or almost
```
