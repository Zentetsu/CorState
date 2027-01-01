# CorState behaviour rules

Status: version 1.12 (2027-01-02). Decisions D1 to D3 and rules B1 to B21 are
agreed. Version 1.1 settles the unclear points found while writing the shared
tests (marked *1.1*), 1.2 four more (marked *1.2*), 1.3 the stop request
and how functions are found (marked *1.3*), 1.4 adds B21, and 1.5 settles how
a file is read where the two versions could differ (marked *1.5*). 1.6 gives
the functions of a C or C++ program a prefixed symbol (marked *1.6*). 1.7
makes the file strict JSON and says what the Python version does with
exceptions (marked *1.7*). 1.8 adds the `sources` key and says what the
commands that create functions do with variables (marked *1.8*).
 1.9 adds the
trace of a run, rules T1 to T12 (marked *1.9*). 1.10 says what a label written
by hand must hold on macOS, and lets the commands that create functions be
told which system the code is for (marked *1.10*). 1.11 changes no rule: it
follows the new names of the code, `cs_action_<name>` and
`cs_evaluation_<name>` for the symbols, `cs_generate` for the command, and
snake_case for the functions of both versions. 1.12 makes the check see a
function written under the prefixed name whose label gives it another symbol
(marked *1.12*).

These rules say what a CorState machine does when it runs. The C and the Python
version must both follow them, and the shared tests check them. C is the main
version (it runs on the robots); Python offers the same behaviour.

"Today" describes the current code. B1 to B12 and the decisions were measured by
running the same 18 small machines through both versions; the loading rules come
from reading the code.

## Decisions

### D1. What happens when no transition is possible? (decided)

**It is an error of design, and the machine stops with an error**, as today.
Whoever draws the machine must plan for transitions that are not ready: a state
that has to wait needs a transition to itself.

- The self-loop runs the action again at each turn (B3). To do something once
  and then wait, use two states: `start_motor -> wait_motor`, with the self-loop
  on `wait_motor`.
- The self-loop must be the last transition of its state in file order. An
  `always` self-loop placed earlier hides the transitions after it.
- A self-loop on an encapsulating state leaves it and enters it again, so the
  inner machine restarts. To wait before leaving `X`, wait in a state inside
  `X`, before its exit.
- The error must be impossible to miss: Python raises an exception, C returns
  an error status, and both name the state that is blocked. *Today Python
  prints `ERROR` and returns normally.*
- *1.1* The error carries the ID of the blocked state; its message also gives
  the state's name in the file. An initial transition that is false is the
  same error, with no state.

### D2. When can an encapsulating state be left? (decided)

Take `work`, which contains `step_a -> step_b`, and a transition `work -> done`.

Today: `work -> done` is tried while the inner states run, mixed with their
transitions in file order. So if its evaluation is `always`, `work` is left as
soon as `step_a` has no other possible transition, and `step_b` never runs. But
the same mechanism is useful to interrupt `work`, and the C test `test_2`
relies on it.

The file does not say which of the two is meant.

**Two kinds of transition leave an encapsulating state.**

| Kind | Tried | Use |
|---|---|---|
| Normal (default) | Only once the inner machine has reached its exit (`-X`) | `work` is finished, continue |
| Interrupt (`"interrupt": true` in the file) | At every step while the state is active (just entered, running or done), before every other transition, outermost state first. One exception: an interrupt `X -> -X` is not tried once `X` is done | Emergency stop, timeout, lost connection |

Consequences: an optional key is added to the file, the designer draws
interrupts differently, and existing machines that rely on interrupting must
mark those transitions.

*1.1* The C `test_2` shows that the key alone may not be enough. Its transition
7 (`1 -> 5`, always true) is taken today only because the inner machine gets
blocked. Marked as an interrupt it fires at once and the inner states never
run; left normal, the blocked inner state is an error (D1). That machine needs
its evaluation changed as well.

### D3. How many final transitions? (decided)

Today: exactly one, otherwise the machine does not start.

In automata theory there is exactly one initial state but a *set* of final
states, which can hold several or be empty. UML state machines allow the same.

**Any number, including none.**

- None: a robot's main machine that never ends. Today it needs a final
  transition that is never taken.
- Several: finished, aborted, failed. This is only a convenience, since they
  can all lead to one last state.
- The designer replaces error E2 by a warning when there is none, because it
  can also be a mistake.
- **Strict option.** For whoever wants the classic convention checked: with
  `strict` on, a machine must have exactly one final transition. The runtimes
  take it when loading and refuse the machine otherwise; the designer has the
  same setting and reports an error instead of the warning. Off by default.

## Rules

### Steps

- **B1** A machine advances in steps. One step tries the candidate transitions
  in order, takes the first whose evaluation is true, and runs the action of
  the state it reaches. A step takes at most one transition.
- **B2** The caller can run one step at a time and gets back `running`,
  `finished` or `error` (D1). A step never waits by itself, so a machine can
  live inside a control loop. `start()` remains, and repeats steps until the
  end.
- **B3** An action runs once each time its state is entered. A self-loop enters
  the state again.
- **B4** At one level, transitions are tried in file order.
- **B5** The evaluation of a transition is called at most once per step, and
  only when its turn comes. Two transitions sharing one function count
  separately. *Today it can be called up to three times in one pass.*
- **B6** Any non-zero (C) or truthy (Python) result is true. *Today C accepts
  only `1`.*

### Nesting

- **B7** Entering an encapsulating state `X` runs the action of `X`. The next
  step tries the interrupts, then the entries `-X -> ...`.
- **B8** `... -> -X` ends the inner machine and runs no action. `X` is still
  active, and the next step tries the interrupts, then its normal transitions
  (D2). If none is true, it is an error (D1).
- **B9** Leaving `X`, normally or by an interrupt, leaves everything inside it.
  None of its transitions is tried afterwards. *Today `X` stays active after a
  normal exit, so the state after it can run twice.*
- **B10** Nesting works the same at any depth. *Today, with two levels or more:
  C forgets the outer levels, and in Python an outer transition taken during an
  exit skips the next action and blocks the machine.*
- **B11** A transition may join a state inside `X` and a state outside it.
  Jumping out leaves `X` and every level crossed. Jumping in enters every level
  crossed and runs their actions, outermost first, then the action of the state
  reached. *Today it is accepted, but the machine loses track: after a jump
  out, the transitions of `X` are still tried from the outside state; after a
  jump in, the action of `X` never runs.* This needs the `parent` key (see File
  format).
- **B12** A transition to `"inf"` ends the whole machine, also from inside.

### Loading, ending, errors

- **B13** Loading fails, with the names listed, when an action or evaluation
  does not exist. *1.3* In C the functions are those the user's program
  declares for its state machine, found by name at load time (`dlsym`): they
  must not be `static`, and the program must export its symbols. *1.6* The
  file keeps the plain name, and the C library looks up a prefixed symbol:
  `cs_action_<name>` for an action, `cs_evaluation_<name>` for an evaluation.
  The macros `CS_ACTION(name)` and `CS_EVALUATION(name)` declare and define a
  function under that symbol, in C and in C++, so the prefix is never written
  by hand and the function is still called `name` in the program. A function
  with the plain symbol only is missing. So a name can never resolve to a
  function of the C library or of another library, nor to a function of the
  other kind; this replaces the rule of 1.5 about system libraries. *1.10* On
  macOS every symbol of C starts with an underscore, which the lookup adds by
  itself. The macros and `extern "C"` give it too, so code written with them
  is the same on every system. Only a label written by hand differs, as a
  label is taken as it is: `asm("cs_action_<name>")` on Linux,
  `asm("_cs_action_<name>")` on macOS. Each is missing on the other system.
  Python
  needs no prefix: it looks the names up in the user's module. *Today the Python loader never fails here, because it first
  writes an empty function for every missing name into the Python file (see
  B20); C loads the file, skips the action, or treats the evaluation as false.*
- **B14** Loading also fails without exactly one initial transition, with two
  states or two transitions sharing an ID, with a transition to an unknown
  state, with an encapsulating state of ID 0 (`-0` equals `0`), with `interrupt`
  on a transition that does not leave an encapsulating state, or with `parent`
  keys that contradict `encapsulation` or form a loop. *1.1* Also: a transition
  from an unknown state; a transition to `-X` that starts neither at `X`, nor
  inside it, nor at its entry `-X`; an ID that is not a whole number from 0 to
  2147483646. *1.2* Also `-X`, as a start or a finish, where `X` is not an
  encapsulating state. When a refusal may come from a file without `parent`
  keys being read differently from its drawing, the message says so and
  suggests adding them.
- **B15** Starting a machine again begins from the initial transition, whatever
  happened before.
- **B16** A stop can be requested from outside, for example from another thread.
  The current action finishes, then the machine ends. *1.3* Nothing more is
  called after that action, even in the middle of a jump into several levels,
  and the step gives `finished`. A request is never lost: one made before the
  machine is started ends that start at once, before the initial transition
  is tried. Starting again afterwards runs normally.
- **B17** The machine can report what it does: transition taken, state entered,
  inner machine finished, end, error. The shared tests compare this report, and the
  designer can later use it to show a running machine.

- **B20** Loading never writes a file. Creating the missing functions
  is a separate, explicit command, as the C branch already does with its
  `cs_generate` tool. *Today the Python `load_json` appends empty
  functions and variables to the user's Python file each time it finds one
  missing, so a misspelt name silently becomes a function that does nothing.*

- **B21** *1.4* A machine cannot be run, changed or freed from inside one of
  its own steps, that is from an action, an evaluation or the report handler.
  Such a call does nothing and is reported as an error, and the step that is
  running is not disturbed. Requesting a stop (B16) and using another machine
  are allowed.

### Python version

- **B22** *1.7* An exception raised by an action, an evaluation or the report
  handler leaves the step and reaches the caller unchanged. The machine is
  then in the `error` state, with the state that was active as the detail, and
  can be started again (B15). `start` raises an error for a blocked machine
  (D1) instead of returning, so that a program that ignores the result still
  stops; `step` returns the three results of B2 as in C. A call refused by
  B21 raises an error at the place of the call: caught there, the step goes on
  undisturbed as in C; not caught, it is an exception like any other.

### C version, for the robots

- **B18** After loading, a step allocates no memory, opens no file and prints
  nothing.
- **B19** Several machines can run in one process without sharing anything.

## Exact order of a step

The machine keeps the active state and, above it, the states that contain it.
An active encapsulating state `X` is in one of three situations: just entered
(nothing inside has started), running (a state inside it is active), or done
(its inner machine reached `-X`).

1. Before the first step nothing is active, and the only candidate is the
   initial transition.
2. Otherwise the candidates are, in this order:
   1. the interrupt transitions of every active encapsulating state, outermost
      state first, in file order within one state (except an interrupt
      `X -> -X` once `X` is done, see below);
   2. then, for the innermost active state `S`:
      - `S` is not encapsulating: the transitions that start at `S`;
      - `S` is just entered: the entries `-S -> ...`;
      - `S` is done: the normal transitions that start at `S`;

      in file order.
3. Evaluations are called in that order, and the first true one is taken. The
   others are not called.
4. Taking a transition:
   - to `"inf"`: the machine is finished;
   - to `-X`: every level inside `X` is left, `X` becomes done, no action runs;
   - to a state `T`: the levels that do not contain `T` are left; the levels
     containing `T` that were not active are entered, outermost first, each
     running its action; then `T` is entered and its action runs. If `T` is
     encapsulating it is just entered. A transition from a state to itself
     leaves it and enters it again.
5. If no evaluation was true, the step is an error and names `S` (D1).
6. *1.1* After `finished` or `error`, a further step calls nothing and gives the
   same result, until the machine is started again (B15).

*1.1* Two cases that follow from point 4 without a special rule:

- From a done state `X` to a state inside it: `X` stays active and its action
  does not run again; only the inner state is entered.
- `X -> -X`: `X` becomes done, or stays done, and nothing runs. As an interrupt
  it ends the inner machine at once and lets the normal exits of `X` follow.
  *1.2* For that reason an interrupt `X -> -X` is not tried once `X` is done:
  otherwise an evaluation that stays true, such as a stop button held down,
  would be taken again at every step and `X` would never be left.
- An interrupt `X -> X` whose evaluation stays true restarts `X` at every step
  and runs its action each time. This follows the rules; the evaluation must
  become false again for the inner machine to advance.

## File format

Two optional keys are added. A file without them means what it means today.

- Transition: `"interrupt": true` (D2). Only on a transition that starts at an
  encapsulating state.
- State: `"parent": <id>`, the state that directly contains it; absent for a
  state at the top level. `encapsulation` stays, and must be true exactly for
  the states named as a parent.
- A file with no `parent` key at all (written by hand, or older): the container
  of each state is worked out by following the transitions from each entry
  `-X -> ...`. A state that can be reached at two different levels makes the
  file ambiguous, and it is refused with a message asking for `parent` keys.
- *1.1* In such a file the reading can differ from the drawing: a state reached
  only by a jump out of `X` is taken to be inside `X`, and a state that nothing
  reaches is taken to be at the top level. A state marked `encapsulation: true`
  with no entry, or an entry `-X -> ...` for a state not marked, is refused.
  The designer always writes `parent`, so its files are never read this way.
- `strict` (D3) is not in the file: it is given when loading.
- *1.8* Loading reads `State` and `Transition` (and `path`, in Python, to
  find the functions), with the keys this document names for each: `id`,
  `action`, `encapsulation` and `parent` in a state; `id`, `id_in`, `id_out`,
  `evaluation` and `interrupt` in a transition. Every other key is ignored,
  whatever its value: `Variable`, `sources`, what the designer adds
  (`CorState`, `display`), and any other key in a state or a transition, such
  as an `interrupt` written in a state.

*1.5* A file is read the same way by both versions. It is refused when:

- it is not valid UTF-8, or holds a NUL character, raw or written as `\u0000`;
- a key appears twice in the same object, anywhere in the file (so two states
  or two transitions cannot share a name);
- an `action` or `evaluation` is not a plain function name: ASCII letters,
  digits and `_`, not starting with a digit;
- one name is used both as an action and as an evaluation;
- `encapsulation` or `interrupt` is present with a value other than `true` or
  `false`, or `parent` is present with a value that is not an ID (`null`
  included: leave the key out for a state at the top level).

`encapsulation` and `interrupt` may be left out, and then mean `false`. An ID
may be written `1.0`: only its value counts, and it must be a whole number.

*1.7* The file is strict JSON (RFC 8259), whatever the parser of each version
would tolerate. It is also refused when it holds:

- a byte order mark;
- a raw control character (below U+0020) inside a text;
- a number with a leading zero (`01`), a leading `+`, or no digit on one side
  of the point (`.5`, `1.`);
- `NaN`, `Infinity` or `-Infinity`;
- an escaped surrogate that is not half of a valid pair (`\ud800` alone);
- anything but white space after the closing brace, or a comment, or a comma
  before a closing bracket;
- objects and lists nested more than 64 levels deep, the outermost object of
  the file being level 1.

A number is never refused for its size alone: a very long number that the
machine does not use, for example in `Variable`, is accepted.

## The commands that create functions

*1.8* Loading never writes (B20). `cs_generate` (C and C++) and
`python -m corstate.generate` (Python) create what a machine file names and the
code does not have yet. Both only add, and never change what exists.

- **Functions in other files.** A C or C++ machine may list more code files:
  `"sources": ["src/camera.cpp", ...]` in `SM`, next to `path`. They are read,
  never written by the creation: a function found in one of them is present,
  so nothing is created twice and the check agrees with loading. New functions
  go into the two files of `path` only. The conversion of old code
  (`--convert`) converts the listed files too. Loading ignores the key,
  whatever its value. Python needs none: a name imported into the module is
  present.
- **Variables.** A variable of `Variable` is created only when it does not
  exist yet, with a type taken from its value; afterwards the code is the
  truth, and the value in the file is not read again.

  | Value in the file | C | C++ | Python |
  |---|---|---|---|
  | `true`, `false` | `bool` | `bool` | `bool` |
  | a whole number that fits a C `int` | `int` | `int` | `int` |
  | a larger whole number | left to the user, with a note | the same | `int` |
  | a number that is not whole | `double` | `double` | `float` |
  | a number too large for a `double` | left to the user, with a note | the same | the same |
  | a text | `const char*` | `std::string` | `str` |
  | a list, an object, `null` | left to the user, with a note | the same | written as it is |

  Only the value of a number counts, not its spelling, as for an ID: `1.0`
  and `1e2` are whole numbers and give `int`, written `1` and `100`. A file
  saved by the designer does not keep the spelling anyway. In Python the same
  holds for the numbers inside a list or an object.

  A missing variable is never a reason for the check to fail, since loading
  does not need it: the check lists it apart, as `name<TAB>variable`, and its
  exit code depends on the functions only.
- **The system the code is for.** *1.10* `cs_generate` judges a
  label written by hand (B13) for one system: the one it runs on, or the one
  named by `--system linux` or `--system macos`, for code that is written on
  one system and built on the other. Any other value is an error of the
  command line. The option changes nothing else: what the command writes is
  the macros, the same for every system.
  - For the system chosen, the check says what loading does there: a
    function with the label of that system is present, as today.
  - A function whose label is the right one for the other system is not
    found on this one. The check gives it the reason `label of another
    system`, and the command leaves it alone like every function that is not
    missing: it is not created again, and neither its declaration nor its
    definition is converted.
  - The old form (the plain name as symbol) is `asm("<name>")`, and for
    macOS also `asm("_<name>")`. The conversion takes both when the label is
    one text. It refuses an old form written in several parts, as it did
    before.
  - A label in several parts, `asm("_" "cs_action_move")` or
    `asm(UNDERSCORE "cs_action_move")`, is judged as the compiler joins it.
    The command knows the prefixes `CS_ACTION_PREFIX` and
    `CS_EVALUATION_PREFIX`, and a name that the files it reads define as
    texts and known names. When they define it more than once, as under
    `#ifdef __APPLE__`, one definition that makes the label right is enough.
  - The command does not compile the label, so the doubt goes to the
    program. What it cannot know stands for nothing or for the underscore,
    and for nothing else: a name without such a definition, a text with a
    backslash beside other parts, or a call as
    `TEXT(__USER_LABEL_PREFIX__)`, which may also give the texts between its
    parentheses. A part of the label under `#if` may be there or not; under
    `#if 0` it is not there. A label that can be the right one counts as
    right.
  - The doubt has limits. A text with a backslash that is the whole label
    is never the right one. A whole `asm(...)` under `#if` counts as
    written; when each branch has its own, one that is right is enough. So
    a function whose only label, under a condition, is the one of the other
    system gets `label of another system`, even where it loads.
  - A function that the program has under two names, as `CS_ACTION(move);`
    in the header and `void cs_action_move(void) {}` in a C source, is found
    when one of them gives the symbol and is defined. Of the two, a name
    whose own label is the one of the other system does not give it, and
    the reason is `label of another system`.
  - *1.12* A label decides the symbol, whatever the function is called. So
    a function written by hand under the prefixed name, whose own label is
    neither the one of the system chosen nor the one of the other system,
    as `void cs_action_move(void) asm("csAction_move");` after a renaming
    that forgot the label, is not found by the library. The check gives it
    the reason `label of another name`. The label counts when it is on a
    declaration of that name that the definition sees: in the same file, or
    in a file that it includes, through files that the command reads. A
    definition cannot carry a label. The command leaves such a function
    alone, as for the label of another system: creating `CS_ACTION(move)`
    beside it would make a second, empty function, which the machine would
    call instead of the one written by hand. The doubt is the same as
    above: a label that can be the right one counts as right, and when each
    branch of an `#if` has its own, one that is right is enough. As for the
    other system, a wrong label under a condition counts as written, even
    where the program loads; and a label that the compiler ignores, because
    it comes after the definition, counts too.
  - *1.12* When several of these are true for one name, the check gives one
    reason, the first of: nothing, when a form that loads is there too (the
    macro with its definition, or a function with the right label);
    `wrong macro`; `label of another system`; `label of another name`;
    then the reasons that a function without a label can have, as `old
    form`, and `missing` last.
  - With `--system linux` the command answers as it did before 1.10, except
    for these four points: a label of the other system, a label in several
    parts or made of a name, a function under two names, a label of another
    name. The conversion is the one of before, on the labels as they are
    joined: it only leaves alone what has the label of another system or of
    another name.

## The trace of a run

*1.9* A machine can record what it does while it runs, and save
it to a file that the designer replays on the drawing. CorState does the
recording; the program only turns it on and says when to save.

| | C and C++ | Python |
|---|---|---|
| Turn it on, with room for `size` events | `cs_start_trace(sm, size, grouped)` | `start_trace(size, grouped=True)` |
| Save what is recorded so far | `cs_save_trace(sm, path)` | `save_trace(path)` |
| Turn it off and forget it | `cs_stop_trace(sm)` | `stop_trace()` |

- **T1** Without `start_trace` nothing is recorded, and a machine runs as
  before. Recording never changes what a machine does.
- **T2** All the memory is reserved when the trace is turned on. In C a step
  still allocates nothing, opens no file and prints nothing (B18).
- **T3** What is recorded is what the machine reports (B17), grouped by step,
  with the time of the step. The report handler of the program is not used
  for it and stays free. A step that reports nothing, after the end or an
  error, is not recorded.
- **T4** When the room is used up, the oldest steps are dropped, whole steps
  only, so the end of the run is always kept. The file says how many steps
  were lost, a grouped entry counting for all of its steps. A single step
  with more events than the whole room is lost with everything before it, so
  that what is kept is always the end of the run, without a hole.
- **T5** A step that reports exactly the same events as the step before it is
  counted and not recorded again: a state that waits on its self-loop takes
  one entry, however long it waits. The entry keeps the number of steps, the
  time of the first and of the last, and the shortest and the longest time
  between two of them in a row, so a loop that lost its rhythm is seen.
- **T11** Grouping can be turned off when the trace is turned on (`grouped`
  false): every step is then recorded with its own time. A state that waits
  fills the room quickly, so this is for short runs.
- **T6** Starting the machine again (B15) goes on in the same trace, with a mark
  where each run starts. The mark is one event of the first step of the run:
  it counts in the room and in the comparison of T5. A trace turned on in the
  middle of a run has no mark before the next run.
- **T7** Saving can be done at any time, several times, from an action or from
  another thread. A step never waits for it. It saves the steps that are
  complete, not the one that is running. It replaces the file only once the
  new one is complete. An error in saving is returned to the caller and
  does not stop the machine. Saving is the one place where memory may be
  taken and a file written, when and where the program asks for it.
- **T12** Turning the trace on or off from inside a step of the same machine
  is refused, like every change of the machine (B21). Saving is allowed
  there, like a stop request.
- **T8** Times are whole microseconds since the trace was turned on, from a clock
  that never goes back. The time of a step is taken when it begins, before
  its evaluations. The file also gives the date and time of the start.
- **T9** Changing the machine (adding or removing a state or a transition,
  loading) empties the trace at once: nothing recorded, nothing lost, the
  same date and the same origin of the times. A call that changes nothing,
  or a check, empties nothing. In Python, a change made through a state or a
  transition that is already in the machine is seen, and empties the trace,
  when the machine is checked next. Turning the trace on again is a new
  trace, with a new date and a new origin.
- **T10** What has not been saved is lost if the program crashes.

### The trace file

One JSON object per line, the same from C and Python. The name is free;
`robot.trace.jsonl` is suggested, and is what the designer looks for.

```json
{"corstate_trace": 1, "date": "2026-12-23T10:12:03Z", "lost": 0, "states": [{"id": 1}, {"id": 2}, {"id": 3}, {"id": 4, "parent": 3}, {"id": 5, "parent": 3}, {"id": 6}], "transitions": [{"id": 0, "id_in": "inf", "id_out": 1}, {"id": 1, "id_in": 1, "id_out": 2}, {"id": 2, "id_in": 2, "id_out": 3}, {"id": 3, "id_in": 2, "id_out": 2}, {"id": 4, "id_in": -3, "id_out": 4}, {"id": 5, "id_in": 4, "id_out": 5}, {"id": 6, "id_in": 5, "id_out": -3}, {"id": 7, "id_in": 5, "id_out": 5}, {"id": 8, "id_in": 3, "id_out": 6}, {"id": 9, "id_in": 3, "id_out": 6, "interrupt": true}, {"id": 10, "id_in": 6, "id_out": "inf"}]}
{"t": 0, "events": [{"start": true}, {"transition": 0}, {"enter": 1}]}
{"t": 2150, "events": [{"transition": 1}, {"enter": 2}]}
{"t": 104300, "events": [{"transition": 3}, {"enter": 2}], "count": 2, "last": 205900, "shortest": 101600, "longest": 101600}
{"t": 307200, "events": [{"transition": 2}, {"enter": 3}]}
{"t": 307260, "events": [{"transition": 4}, {"enter": 4}]}
{"t": 412800, "events": [{"transition": 5}, {"enter": 5}]}
{"t": 446100, "events": [{"transition": 7}, {"enter": 5}], "count": 3999, "last": 133712400, "shortest": 33180, "longest": 34050}
{"t": 133745700, "events": [{"transition": 6}, {"inner": 3}]}
{"t": 133745760, "events": [{"transition": 8}, {"enter": 6}]}
{"t": 133751900, "events": [{"transition": 10}, {"end": true}]}
```

The steps of this example are those of a real run; the times are made up.

- The first line describes the machine that ran, by its IDs and with the keys
  of the machine file, the transitions in file order. The designer compares
  it with the drawing and says what has changed since. It is the machine as
  a check last accepted it; a machine changed since, or never accepted, has
  empty `states` and `transitions`, and no step.
- Two steps may have the same time.
- A trace made by simulating a drawing in the designer, without any program,
  has `"simulated": true` right after `lost`, and its times count one second
  for each step. The runtimes never write that key.
- Every other line is a step: `transition` taken, state `enter`ed, `inner`
  machine finished, `end`, or `error` with the blocked state (`null` for
  none), then `code`, the name of the error (`"BLOCKED"`), and `message`.
  `start` opens each run (T6).
- The two versions write the same bytes for the same run, times apart: the
  keys in the order shown (`"grouped": false`, when there, right after
  `lost`), one space after each `:` and `,`, the states sorted by ID, each
  with the `parent` the machine uses, also when it was worked out from the
  transitions. A text is written in UTF-8 as it is, with `\"`, `\\`, the
  short forms `\b` `\f` `\n` `\r` `\t`, and `\u00xx` in lower case for
  the other control characters. The shared tests compare them.
- `count`, `last`, `shortest` and `longest` are there only for repeated steps
  (T5): how many, the time of the last one, and the shortest and the longest
  time between two in a row. A self-loop taken once is a line like any other.
- The first line has `"grouped": false` for a trace recorded without grouping
  (T11).

## Changes in the designer

- Interrupt transitions: the `interrupt` key, a different line, and a way to
  switch a transition between the two kinds (D2).
- A warning when a self-loop is not the last transition tried in its state (D1).
- E2 becomes a warning, for no final transition only; with the strict setting it
  stays an error and also covers several final transitions (D3).
- The `parent` key is written for every nested state, from the drawing (B11).
- Missing functions stay a warning (W6), and the designer can offer the
  "create missing functions" command (B20).

## Shared tests

Each test is a machine, the answers its evaluations give, and the expected
sequence of evaluation calls and actions, with the final result. The same files
are run by both versions. Rules about the calling interface (B2, B16, B18, B19)
are checked by each version's own tests.
