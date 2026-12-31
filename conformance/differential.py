"""
File: differential.py
Created Date: Tuesday, December 22nd 2026, 9:01:46 pm
Author: Zentetsu

----

Last Modified: Thu Dec 31 2026
Modified By: Zentetsu

----

Project: CorState
Copyright (c) 2026 Zentetsu

----

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.

----

HISTORY:
Date      	By	Comments
----------	---	---------------------------------------------------------
"""  # noqa

"""Compare two targets on random machines, with random answers.

    python3 conformance/differential.py                        20,000 machines, on the model and on the Python package
    python3 conformance/differential.py --count 2000 cs        on the model and on the C library
    python3 conformance/differential.py --texts                on one machine, whose file holds random texts, JSON or almost
    python3 conformance/differential.py --seed 7 --only 1234   one machine again, printed as a case

Every machine depends on the seed and on its own number only, so a difference can be run again alone. Two targets agree when they
give the same result, the same calls step by step and the same blocked state. The messages are not compared.
Exits with 1 if there is a difference.
"""

import argparse
import collections
import importlib
import json
import random
import sys

sys.dont_write_bytecode = True

TARGETS = ["reference", "cs", "python"]
MAX_SHOWN = 5
VALUES = ["0", "-1", "12", "1.5", "-0.0", "1e5", "2E-3", "1.25e+10", '""', '"a b"', '"\\u00e9"', '"\\ud83d\\ude00"', '"\\\\"', '"\\n\\/"', "true", "null", "[]", "{}", '"é☃"']
PIECES = ["0", "1", "-", "+", ".", "e", "E", '"', "\\", "\\u", "\\ud83d", "\\ude00", "\\u0000", "\\u12", "/", "//", "/**/", ",", ":", "[", "]", "{", "}", " ", "\t", "\n"]
PIECES += ["\r", "\f", "\u00a0", "\ufeff", "\x00", "\x1f", "\x7f", "NaN", "Infinity", "nul", "true", "'", "x", "_", "٣", '"a":1,', '"b"', ""]
LARGE_ID = 2147483646
MAX_TRANSITIONS = 32  # what cs_harness.c can hold


def make_case(seed, number):
    """Make a random machine. Most of them are valid; the others have one or two changes that may break a rule.

    Args:
        seed (int): seed of the whole run
        number (int): number of the machine

    Returns:
        dict: case, without expectation

    """
    generator = random.Random(f"{seed}/{number}")
    states = make_states(generator)
    transitions = make_transitions(generator, states)

    if generator.random() < 0.25:
        for state in states:
            state.pop("parent", None)
    if generator.random() < 0.3:
        for _ in range(generator.randint(1, 2)):
            break_something(generator, states, transitions)

    names = [f"e{number}" for number in range(len(transitions))]
    if generator.random() < 0.1:
        names = [generator.choice(names) for _ in names]
    for transition, name in zip(transitions, names):
        transition["evaluation"] = name

    machine = {
        "State": {f"s{index}": state for index, state in enumerate(states)},
        "Transition": {f"t{index}": transition for index, transition in enumerate(transitions)},
    }
    case = {"name": f"random_{seed}_{number}", "StateMachine": machine, "answers": make_answers(generator, names)}
    case.update(steps=generator.randint(5, 25), starts=generator.randint(1, 3), strict=generator.random() < 0.1)
    if generator.random() < 0.02:
        case["missing"] = [generator.choice(names + [state["action"] for state in states])]
    return case


def make_text_case(seed, number):
    """Make a file whose machine is right, with a value that is JSON or almost JSON in its variables.

    Args:
        seed (int): seed of the whole run
        number (int): number of the file

    Returns:
        dict: case with a text, without expectation

    """
    generator = random.Random(f"text/{seed}/{number}")
    text = "".join(generator.choice(VALUES) for _ in range(generator.choice([1, 1, 1, 1, 2])))
    for _ in range(generator.randint(0, 4)):
        text = generator.choice(["[%s]", "[1, %s]", "[%s, null]", '{"a":%s}', '{"b" : 0, "c":%s }', "[\n%s\t]"]).replace("%s", text)
    for _ in range(generator.choice([0, 0, 1, 1, 2])):
        place = generator.randrange(len(text) + 1)
        text = text[:place] + generator.choice(PIECES) + text[place + generator.randint(0, 2) :]

    machine = {
        "State": {"idle": {"id": 1, "action": "idle"}},
        "Transition": {"in": {"id": 0, "id_in": "inf", "id_out": 1, "evaluation": "go"}, "out": {"id": 1, "id_in": 1, "id_out": "inf", "evaluation": "end"}},
    }
    lines = ['{"SM": {"path": ["machine.h", "machine.c"], "StateMachine": {', f'"Variable": {{"value": {text}}},', json.dumps(machine)[1:] + "}}"]
    return {"name": f"text_{seed}_{number}", "text": "\n".join(lines).split("\n"), "StateMachine": machine}


def make_states(generator):
    """Make states inside each other, up to four levels.

    Args:
        generator (random.Random): source of the choices

    Returns:
        list: states, as in a file

    """
    count = generator.randint(1, 8)
    ids = generator.sample(range(1, 12), count)
    if generator.random() < 0.05:
        ids[0] = LARGE_ID

    parents, depths = {}, {}
    for index, state_id in enumerate(ids):
        possible = [other for other in ids[:index] if depths[other] < 3]
        parents[state_id] = generator.choice(possible) if possible and generator.random() < 0.55 else None
        depths[state_id] = 0 if parents[state_id] is None else depths[parents[state_id]] + 1

    states = []
    for index, state_id in enumerate(ids):
        state = {"id": state_id, "action": f"a{index}", "encapsulation": state_id in parents.values()}
        if parents[state_id] is not None:
            state["parent"] = parents[state_id]
        states.append(state)
    if generator.random() < 0.1 and not states[0]["encapsulation"]:
        states[0]["id"] = 0
    generator.shuffle(states)
    return states


def make_transitions(generator, states):
    """Make transitions that respect the rules: mostly between neighbours, sometimes across the levels.

    Args:
        generator (random.Random): source of the choices
        states (list): states, as in a file

    Returns:
        list: transitions, as in a file

    """
    ids = [state["id"] for state in states]
    parents = {state["id"]: state.get("parent") for state in states}
    ends = [("inf", generator.choice([state_id for state_id in ids if parents[state_id] is None] if generator.random() < 0.8 else ids), False)]

    for state_id in ids:
        level = [other for other in ids if parents[other] == parents[state_id]]
        targets = [generator.choice(level if generator.random() < 0.75 else ids) for _ in range(generator.randint(1, 3))]
        containers = find_containers(parents, state_id)
        targets += [-container for container in containers if generator.random() < 0.4]
        targets += ["inf"] if generator.random() < 0.25 else []
        children = [other for other in ids if parents[other] == state_id]
        ends += [(state_id, target, bool(children) and generator.random() < 0.3) for target in targets]
        if children:
            ends += [(-state_id, generator.choice(children), False) for _ in range(generator.randint(1, 2))]
            ends += [(state_id, -state_id, generator.random() < 0.7)] if generator.random() < 0.2 else []
            ends += [(-state_id, -state_id, False)] if generator.random() < 0.1 else []

    others = generator.sample(ends[1:], min(len(ends), MAX_TRANSITIONS) - 1)
    ends = others + ends[:1]
    generator.shuffle(ends)
    transitions = []
    for number, (origin, target, is_interrupt) in zip(generator.sample(range(100), len(ends)), ends):
        transition = {"id": number, "id_in": origin, "id_out": target}
        if is_interrupt or generator.random() < 0.05:
            transition["interrupt"] = is_interrupt
        transitions.append(transition)
    return transitions


def find_containers(parents, state_id):
    """List the states that contain a state.

    Args:
        parents (dict): container of each state, or None
        state_id (int): ID of the state

    Returns:
        list: IDs, innermost first

    """
    containers = []
    while parents[state_id] is not None:
        state_id = parents[state_id]
        containers.append(state_id)
    return containers


def break_something(generator, states, transitions):
    """Change one value, so that the machine may break a rule.

    Args:
        generator (random.Random): source of the choices
        states (list): states, changed
        transitions (list): transitions, changed

    """
    state, transition = generator.choice(states), generator.choice(transitions)
    known = [other["id"] for other in states if type(other["id"]) is int]
    end = generator.choice(["inf", 0, 13, generator.choice(known or [1]), -generator.choice(known or [1]), 1.0, 1.5, True, None, "1", -LARGE_ID - 1])
    changes = [
        (state, "id", generator.choice([generator.choice(known or [1]), 0, -1, 2.0, 2.5, LARGE_ID + 1, "2", None, True])),
        (state, "encapsulation", generator.choice([True, False, not state.get("encapsulation"), 1, None])),
        (state, "parent", generator.choice([generator.choice(known or [1]), state["id"], 13, 0, -1, None, 1.0, "1"])),
        (transition, "id", generator.choice([generator.choice(transitions)["id"], -1, 3.0, 3.5, None])),
        (transition, "id_in", end),
        (transition, "id_out", end),
        (transition, "interrupt", generator.choice([True, False, 1, None])),
    ]
    item, key, value = generator.choice(changes)
    if generator.random() < 0.15:
        item.pop(generator.choice(["encapsulation", "parent", "interrupt"]), None)
    else:
        item[key] = value


def make_answers(generator, names):
    """Choose what the evaluations return, call after call.

    Args:
        generator (random.Random): source of the choices
        names (list): names of the evaluations

    Returns:
        dict: answers by name

    """
    chance = generator.choice([0.35, 0.5, 0.7])
    answers = {}
    for name in dict.fromkeys(names):
        values = [generator.random() < chance for _ in range(generator.randint(1, 6))]
        answers[name] = [generator.choice([1, 2, -1, True]) if value else generator.choice([0, False]) for value in values]
    return answers


def summarize(outcome):
    """Keep what two targets must have in common.

    Args:
        outcome (Outcome): what a target did

    Returns:
        tuple: result, trace and blocked state

    """
    if outcome.result == "refused":
        return (outcome.result,)
    return outcome.result, outcome.trace, outcome.blocked if outcome.result == "error" else None


def compare(first, second, make, seed, numbers, is_printing):
    """Run machines on two targets, and print the differences.

    Args:
        first (module): target
        second (module): target
        make (Callable): function that makes a case from the seed and a number
        seed (int): seed of the run
        numbers (Iterable[int]): numbers of the machines
        is_printing (bool): whether to print the machines even without a difference

    Returns:
        tuple: number of machines by result, number of steps that called something, number of differences

    """
    results, step_count, differences = collections.Counter(), 0, 0
    for number in numbers:
        case = make(seed, number)
        outcomes = [first.run(case), second.run(case)]
        results[outcomes[0].result] += 1
        step_count += len(outcomes[0].trace)
        is_different = summarize(outcomes[0]) != summarize(outcomes[1])
        differences += is_different
        if is_printing or (is_different and differences <= MAX_SHOWN):
            print(json.dumps(case, indent=1))
            for outcome in outcomes:
                print(outcome)
    return results, step_count, differences


def main():
    """Run what the command line asks for.

    Returns:
        int: 1 if there is a difference, 0 otherwise

    """
    parser = argparse.ArgumentParser(description="Compare a target with the model on random machines.")
    parser.add_argument("target", nargs="?", choices=TARGETS, default="python")
    parser.add_argument("--count", type=int, default=20000, help="number of machines")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--texts", action="store_true", help="compare how files are read, instead of how machines run")
    parser.add_argument("--only", type=int, help="number of the only machine to run")
    options = parser.parse_args()

    targets = [importlib.import_module("targets." + name) for name in ("reference", options.target)]
    for target in targets:
        reason = target.prepare(options)
        if reason:
            sys.exit(f"{target.__name__}: {reason}")

    numbers = range(options.count) if options.only is None else [options.only]
    try:
        results, step_count, differences = compare(targets[0], targets[1], make_text_case if options.texts else make_case, options.seed, numbers, options.only is not None)
    finally:
        for target in targets:
            target.close()

    counted = ", ".join(f"{count} {result}" for result, count in results.most_common())
    print(f"reference and {options.target}, seed {options.seed}: {len(numbers)} {'files' if options.texts else 'machines'} ({counted}), {step_count} steps, {differences} differences")
    return 1 if differences else 0


if __name__ == "__main__":
    sys.exit(main())
