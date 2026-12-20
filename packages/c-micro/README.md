# micro-jet

Jet for microcontrollers: [Jet](https://github.com/hansbinderup/jet) rules,
loaded from their usual JSON text and evaluated with no malloc and no
recursion. Memory comes from one buffer the app passes in, or from a heap or
pool of its own. It supports a subset of Jet (no
`json` type); a rule outside it fails to load with the code `unsupported`.

This archive is a CMake package with one target, `microjet::microjet`: a C99
library, plus `microjet.hpp`, a C++17 wrapper that needs no exceptions, RTTI,
virtual functions or heap.

```cmake
include(FetchContent)
FetchContent_Declare(microjet URL https://github.com/hansbinderup/jet/releases/download/vX.Y.Z/jet-micro-X.Y.Z.tar.gz)
FetchContent_MakeAvailable(microjet)
target_link_libraries(app PRIVATE microjet::microjet)
```

```cpp
#include <microjet/microjet.hpp>

static unsigned char buf[8192];  // the program, and room to load and run it

auto rules = microjet::parse(text, buf);
microjet::Run run(rules);
run.set("temp", 21.5);
if (run.eval() == MICROJET_OK) fan = run.get_int("fan").value_or(0);
```

Many rules from a pool: any type with `allocate` and `deallocate` works.

```cpp
struct Heap {
    void* allocate(std::size_t n) { return k_heap_alloc(&rules_heap, n, K_NO_WAIT); }
    void deallocate(void* p) { k_heap_free(&rules_heap, p); }
};
using Rules = microjet::Program<Heap>;
Rules rules = Rules::parse(text);  // holds exactly its own size; frees it when it goes
microjet::Run run(rules);          // takes chunks from the same heap
```

Or install it (`cmake -S . -B build && cmake --install build`) and use
`find_package(microjet)`. Without CMake, copy `include/microjet/` onto your
include path and define `MICROJET_IMPLEMENTATION` in one `.c` file before
including `microjet.h`. Set `-DMICROJET_PRESET=NUMERIC` (no strings or
dates) or `MINIMAL` (bool and int only) and `-DMICROJET_ERROR_STRINGS=OFF` to
save flash; a rule that needs a feature you left out fails to load as
`unsupported`.
