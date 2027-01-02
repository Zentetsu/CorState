# CorState

State machines described in a JSON file, for programs in Python. Python 3.10 and later, Linux and macOS, no dependency.

The same machines run in C and in C++ with the C library of the same [repository](https://github.com/Zentetsu/CorState), which also holds
the documentation: the README, the rules that both versions follow (`docs/BEHAVIOR.md`), and what to change in a program written for an older
version (`docs/MIGRATION.md`).

`tank.json` describes the machine, and names the Python file that holds its functions:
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
`tank.py`:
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
The program, which prints `full at 3`:
```python
from corstate import StateMachine

machine = StateMachine("tank")
machine.load_json("tank.json")
machine.start()
```

`python3 -m corstate.generate tank.json` creates in `tank.py` the functions that it does not have yet.

GPL-3.0-only: see `LICENSE`.
