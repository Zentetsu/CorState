# CorState
Lightweight and versatile State Machine library

### Features
* State Machine implementation
* Load structure from JSON file
* GUI editor

### Ongoing
* Documentation

### Future improvement
* Petry Net implementation

### Status
The C library is being rewritten on this branch: the API is there, the machines do not run yet. See
[docs/BEHAVIOR.md](docs/BEHAVIOR.md) for what it must do and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for how the code
is organized.

### Building process

```console
> cmake -B build # CONDA ENV add: -DCMAKE_INSTALL_PREFIX=$CONDA_PREFIX
> cmake --build build && cmake --install build
```
Add ``-DBUILD_TESTS=ON`` for the tests, and ``-DBUILD_TOOLS=ON`` for the code generation.

### Use case
#### Code generation from JSON file
```console
> generateStateMachine -f ./path/to/file.json
```

#### Build and call
```cmake
find_package(CorState REQUIRED)
target_link_libraries(robot PRIVATE CorState::CorState)
```
```c
#include <corstate/corstate.h>
```

### More
[![License: GPL v3](https://img.shields.io/badge/License-GPL%20v3-blue.svg)](http://www.gnu.org/licenses/gpl-3.0)