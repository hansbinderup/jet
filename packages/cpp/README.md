# Jet for C++

The C++17 runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. Header-only;
its only dependency is [nlohmann/json](https://github.com/nlohmann/json) 3.11+.

This archive is a CMake package with one target, `jet::jet`:

```cmake
include(FetchContent)
FetchContent_Declare(jet URL https://github.com/hansbinderup/jet/releases/download/vX.Y.Z/jet-cpp-X.Y.Z.tar.gz)
FetchContent_MakeAvailable(jet)
target_link_libraries(app PRIVATE jet::jet)
```

Or install it (`cmake -S . -B build && cmake --install build`) and use
`find_package(jet)`. Without CMake, copy `include/jet/jet.hpp` onto your
include path.

See the [C++ guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/cpp.md).
