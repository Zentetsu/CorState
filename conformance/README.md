# Conformance cases

`docs/BEHAVIOR.md` says how a CorState machine behaves. This folder turns it into
cases that the Python and the C version must both pass.

    cases/        one JSON file per case
    reference/    docs/BEHAVIOR.md as a small Python model, to check the cases themselves
    targets/      how to run a case on the model, on the C library, and on today's Python package
    run.py        runs the cases (python3 only, nothing to install)

## Running

    python3 conformance/run.py reference         # the model: must always pass
    python3 conformance/run.py cs                # the C library of this repository, project/cs
    python3 conformance/run.py python            # today's Python package, when the repository holds it
    python3 conformance/run.py python -v b9 d2   # cases starting with b9 or d2, with traces

The `cs` target compiles the sources of `project/cs` with `targets/csHarness.c` in a
temporary folder, and loads each case with `csLoadJSONFile`, then drives it with
`csStep`. It only needs a C compiler. Every case must pass.

A target that cannot run is skipped: `cs` without a compiler, `python` without the
package. The exit code is not zero when a case fails.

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
the next start. An engine that cannot run step by step is compared on the
sequence of calls only, and stopped after the last expected call when the
result is `running`.

In one case, each action and each evaluation has its own name, so that a trace is
never ambiguous. The exceptions are `b5_shared_evaluation`, `file_action_of_two_states` and
`file_name_of_an_action_and_an_evaluation`, which are about sharing. Expectations are written by hand from `docs/BEHAVIOR.md`, never copied
from what an engine does.

## Verdicts

| Verdict | Meaning |
|---|---|
| `pass` | The expected calls and result. |
| `not expressible` | The version has no way to describe this machine, so nothing was run. Not a failure. |
| `bad error report` | The right calls and an error, but the caller is not told, or the state is not named (D1). |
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
from this branch, and its target `c` with it; `python` runs the old package until it
is rewritten too.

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
