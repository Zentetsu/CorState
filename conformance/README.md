# Conformance cases

`docs/BEHAVIOR.md` says how a CorState machine behaves. This folder turns it into
cases that the Python and the C version must both pass.

    cases/        one JSON file per case
    reference/    docs/BEHAVIOR.md as a small Python model, to check the cases themselves
    scenarios/    cases made for the trace files, with the lines expected
    targets/      how to run a case on the model, on the C library, and on the Python package
    run.py        runs the cases (python3 only, nothing to install)
    differential.py  compares a target with the model on random machines
    codes.py      compares the error codes of the C and of the Python version
    traces.py     compares the trace files of a target with those of the model

## Running

    python3 conformance/run.py reference         # the model: must always pass
    python3 conformance/run.py cs                # the C library of this repository, project/cs
    python3 conformance/run.py python            # the Python package of this repository, python/corstate
    python3 conformance/run.py python -v b9 d2   # cases starting with b9 or d2, with traces

The `cs` target compiles the sources of `project/cs` with `targets/cs_harness.c` in a
temporary folder, and loads each case with `cs_load_json_file`, then drives it with
`cs_step`. It only needs a C compiler. Every case must pass.

The `python` target writes each case as a machine file, with a Python file that holds its
functions, in a new temporary folder. It loads the machine with `load_json`, then drives it with
`step`. A case with its own `text` names a C header and a C source, which C does not read when
it loads: the target puts the name of the Python file in their place. Every case must pass.

A target that cannot run is skipped: `cs` without a compiler. `python` is never skipped: without
the package it fails. The exit code is not zero when a case fails.

## Random machines

    python3 conformance/differential.py                       # 20,000 machines: the model and the Python package
    python3 conformance/differential.py --count 2000 cs       # the model and the C library
    python3 conformance/differential.py --texts               # random files, JSON or almost, on one machine
    python3 conformance/differential.py --seed 7 --only 1234  # one machine again, printed as a case

A machine depends only on the seed and on its number. Two targets must give the same result, the
same calls step by step, and the same blocked state. A difference is a mistake of one of them, or
something that `docs/BEHAVIOR.md` does not say.

## Error codes

    python3 conformance/codes.py        # every case that is refused, or that ends with an error
    python3 conformance/codes.py b14    # only some cases

The two versions must refuse a machine for the same reason, and not only refuse it. This prints
the code of C and the code of Python side by side, and compares the two lists of codes. The exit
code is not zero when a number differs. The codes that one version has alone are listed in the script.

## Trace files

    python3 conformance/traces.py reference          # the model, with the lines written by hand
    python3 conformance/traces.py cs                 # the C library
    python3 conformance/traces.py python             # the Python package
    python3 conformance/traces.py cs -v trace_stop   # only some cases or scenarios, with the files that differ

Each case that loads is run with the trace on, in a room for 1,000 events, then without grouping, then in a room for 5 events, where steps are lost. The file
that the target saves must be the one of the model, byte for byte, once the date and the times are replaced by `*`. The times are only checked for sense: they
never go back, and the shortest and the longest agree with the first, the last and the count. `Trace` in `reference/model.py` applies the rules literally: it
keeps every step, and drops or groups them when it writes the file.

`scenarios/` has what the cases do not reach: a long wait, several starts, errors, stops, small rooms. A scenario is a case with these differences:

| Field | Meaning |
|---|---|
| `stopIn` | Optional. The action or the evaluation that requests a stop each time it is called (B16). |
| `trace.size`, `trace.grouped` | The room and the grouping of the trace, turned on after loading. |
| `expect.lost` | The number of steps lost, in the first line. |
| `expect.first` | Optional. The whole first line, with its date replaced by `*`. |
| `expect.steps` | The other lines, with `*` in the place of the times. |

`run.py` does not read them. The lines are written by hand from `docs/BEHAVIOR.md`, as the traces of the cases are, and the model must give them too.

A target records a trace when `run` gets `trace=(size, grouped)`: it turns it on after loading, saves it after the last step, and gives the content of the file in
`Outcome.saved`. Not covered here: saving during the run, changes of the machine (T9), refusals (T12) and errors of writing, which each version tests.

## A case

    {
      "name": "d1_blocked_state",
      "checks": ["D1"],
      "shows": "No true transition is an error naming the state, ...",
      "StateMachine": {
        "State": {
          "idle": {"id": 1, "action": "idle", "encapsulation": false},
          "work": {"id": 2, "action": "work", "encapsulation": false}
        },
        "Transition": {
          "in": {"id": 0, "id_in": "inf", "id_out": 1, "evaluation": "start"},
          "go": {"id": 1, "id_in": 1, "id_out": 2, "evaluation": "go"},
          "out": {"id": 2, "id_in": 2, "id_out": "inf", "evaluation": "end"}
        }
      },
      "answers": {"go": [false, true]},
      "expect": {
        "result": "error",
        "blocked": 1,
        "mentions": ["idle"],
        "trace": [
          "start=true [idle]",
          "go=false"
        ]
      }
    }

What a runner does with each field:

| Field | Meaning |
|---|---|
| `name` | Same as the file name. |
| `checks` | The rules and decisions of `docs/BEHAVIOR.md` the case is about; `File format` and `Exact order` are its sections. For the report only. |
| `shows` | One sentence for the reader. |
| `StateMachine` | The content of `SM.StateMachine` in a CorState file, without `Variable` (add an empty one if a loader wants it). The order of the transitions is significant: read the JSON with a parser that keeps it. |
| `text` | Optional. The lines of the whole file, for what `StateMachine` cannot show, such as a key written twice. The loader must read exactly this text; `StateMachine` then only gives the names and the meaning. |
| `bytes` | Optional, with `text`. A mark in the text → the bytes to put in its place, in hexadecimal, for a file that is not valid UTF-8. |
| `answers` | For each evaluation name, the values it returns, call after call, whichever transition calls it. The last value repeats. An evaluation that is not listed always returns `true`. Values are booleans or integers; in C, `true` is 1 and `false` is 0. |
| `strict` | Optional, default `false`. The loading option of D3. |
| `missing` | Optional. Names of actions and evaluations that must **not** exist when loading. All the others exist. |
| `steps` | Optional. Run exactly this number of steps for each start, going on after the machine has ended: such a step must call nothing and give the same result. Without it, run until the machine ends; a runner needs its own guard against endless loops. |
| `starts` | Optional, default 1. How many times to start the machine, without loading it again. A start follows the end of the previous one, whatever its result. The answers continue, they do not begin again. |
| `expect.result` | `refused`: loading fails, and nothing is called. Otherwise loading succeeds and the last start ends with `finished`, `error`, or `running` (still going after `steps` steps). |
| `expect.blocked` | With `error`: the state ID the error must carry, or `null` if no state was active (false initial transition). |
| `expect.mentions` | Optional, with `refused` or `error`: texts that the error message must contain, such as the name of the blocked state in the file. |
| `expect.trace` | Except with `refused`: every call, in order. |

In the trace, each line is one step:

- `name=value`: the evaluation `name` was called and returned `value`;
- `[name]`: the action `name` was run.

A step that calls nothing has no line. `(start-again)`, alone on its line, marks
the next start.

In one case, each action and each evaluation has its own name, so that a trace is
never ambiguous. The exceptions are `b5_shared_evaluation`, `file_action_of_two_states` and
`file_name_of_an_action_and_an_evaluation`, which are about sharing. Expectations are written by hand from `docs/BEHAVIOR.md`, never copied
from what an engine does.

## Verdicts

| Verdict | Meaning |
|---|---|
| `pass` | The expected calls and result. |
| `bad error report` | The right calls and an error, but the state is not named (D1). |
| `wrong calls` | The right actions and result, but not the right evaluation calls (B5). |
| `luck` | One of the above, but wrong with an equivalent file order. |
| `different` | Other actions, or another result. |
| `crash` | An exception or a signal. |

File order only matters between transitions that are tried together (same start,
same kind). The runner therefore runs each case again with the others
interleaved differently; `luck` is a result that does not survive this.

## The versions before the rewrite

The starting point of the audit, measured on 2026-12-22 for `docs/BEHAVIOR.md` 1.2
(Python: `master` at 2667ccb; C: a build of `origin/C`). The old C library is gone
from this branch, and its target `c` with it. So is the old Python package: `python` now runs
the new one. These verdicts had one more value, `not expressible`: the version had no way to
describe the machine.

    reference: 105 cases, 105 pass
    python: 105 cases, 20 pass, 22 not expressible, 3 bad error report, 3 wrong calls, 5 luck, 51 different, 1 crash
    c: 105 cases, 19 pass, 22 not expressible, 2 bad error report, 3 wrong calls, 8 luck, 50 different, 1 crash

These versions know neither `interrupt`, nor `parent`, nor `strict`, and have no
step function:

- a case with `interrupt`, or with steps after the end, is not expressible;
- `parent` is left out and the machine is run without it, unless its keys are the
  only mistake of the case;
- `strict` is left out: they always want exactly one final transition, so they
  pass the strict cases without having the option.

The machines were built through the public functions of each version, not through
its JSON loader, except the cases with `missing` on Python. The cases added since
for 1.5, `file_*`, are not in these numbers.

## Not covered here

Checked by each version's own tests, because they are about the calling
interface: B2 (step by step), B16 (stop request), B17 (report), B18 (no
allocation), B19 (several machines), B20 (loading never writes a file).
