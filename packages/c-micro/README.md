# micro-jet

Jet for microcontrollers: [Jet](https://github.com/hansbinderup/jet) rules,
loaded from their usual JSON text and evaluated with no malloc and no
recursion. The app passes in every buffer. It supports a subset of Jet (no
`json` type); a rule outside it fails to load with the code `unsupported`.

This archive is a CMake package with one target, `microjet::microjet`: a C99
library, plus `microjet.hpp`, a C++17 wrapper that needs no exceptions, RTTI
or heap.

```cmake
include(FetchContent)
FetchContent_Declare(microjet URL https://github.com/hansbinderup/jet/releases/download/vX.Y.Z/jet-micro-X.Y.Z.tar.gz)
FetchContent_MakeAvailable(microjet)
target_link_libraries(app PRIVATE microjet::microjet)
```

```cpp
#include <microjet/microjet.hpp>

static unsigned char program_buf[2048], scratch[8192], arena[2048];

auto rules = microjet::Program::parse(text, program_buf, scratch);
microjet::Run run(rules, arena);
run.set("temp", 21.5);
if (run.eval() == MICROJET_OK) fan = run.get_int("fan").value_or(0);
```

Or install it (`cmake -S . -B build && cmake --install build`) and use
`find_package(microjet)`. Without CMake, copy `include/microjet/` onto your
include path and define `MICROJET_IMPLEMENTATION` in one `.c` file before
including `microjet.h`. Set `-DMICROJET_PRESET=NUMERIC` (no strings or
dates) or `MINIMAL` (bool and int only) and `-DMICROJET_ERROR_STRINGS=OFF` to
save flash; a rule that needs a feature you left out fails to load as
`unsupported`.
