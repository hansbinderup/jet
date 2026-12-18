# Jet for C++

A single header, `jet.hpp`, for C++17. Its only dependency is
[nlohmann/json](https://github.com/nlohmann/json) (tested with 3.12).

## Install

Each [release](https://github.com/hansbinderup/jet/releases) has a CMake
package, `jet-cpp-X.Y.Z.tar.gz`, with one target: `jet::jet`. It brings the
include path, C++17 and nlohmann/json with it.

**FetchContent** (no package manager needed):

```cmake
include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
set(JET_VERSION 0.5.1)  # x-release-please-version
FetchContent_Declare(jet URL https://github.com/hansbinderup/jet/releases/download/v${JET_VERSION}/jet-cpp-${JET_VERSION}.tar.gz)
FetchContent_MakeAvailable(json jet)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE jet::jet)
```

Jet uses your `nlohmann_json::nlohmann_json` target if you already have one,
and otherwise looks for an installed nlohmann/json (3.11 or later), so you can
drop the `json` lines if it is installed.

**Installed, with find_package**: unpack the tarball, then

```sh
cmake -S jet-cpp-X.Y.Z -B build && cmake --install build --prefix /usr/local
```

```cmake
find_package(jet REQUIRED)
target_link_libraries(app PRIVATE jet::jet)
```

When you ask for a version, such as `find_package(jet 0.3)`, only 0.3.x
matches before 1.0, since a minor release may change things.

**Without CMake**: download [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp),
put it on your include path as `jet/jet.hpp`, and make nlohmann/json available.

**vcpkg**: each release also has `jet-vcpkg-port-X.Y.Z.tar.gz`, a vcpkg
port named `jet-lang` that installs the same tarball. Unpack it into a folder
of overlay ports and install it:

```sh
mkdir -p ports && tar -xzf jet-vcpkg-port-X.Y.Z.tar.gz -C ports
vcpkg install jet-lang --overlay-ports=ports
```

In manifest mode, add `"jet-lang"` to the `dependencies` in your
`vcpkg.json` and point `vcpkg-configuration.json` at the folder:
`{ "overlay-ports": ["./ports"] }`. Either way, CMake uses it like this:

```cmake
find_package(jet CONFIG REQUIRED)
target_link_libraries(app PRIVATE jet::jet)
```

## Load and evaluate

```cpp
#include <jet/jet.hpp>

// Load once: parses and type-checks the rules.
std::optional<jet::Program> rules;
try {
    rules = jet::Program::parse(rules_text);   // or jet::Program(nlohmann::json)
} catch (const jet::Error& e) {
    return report(std::string("rule rejected: ") + e.what());
}

// Evaluate as often as you like.
nlohmann::json inputs = {{"orders", nlohmann::json::array()}, {"country", "DK"}};
try {
    nlohmann::json out = rules->evaluate(inputs);   // {"fee": 39, "total": 0}
} catch (const jet::RuntimeError& e) {
    report(std::string("evaluation failed: ") + e.what());
}
```

A `Program` is immutable after loading, so one instance can be shared between
threads.

## Errors

| Exception | When | Example message |
|---|---|---|
| `jet::Error` | Loading: syntax, unknown name, type mismatch, cycle | `steps.total, column 12: unknown name 'qty'` |
| `jet::RuntimeError` | Evaluating: bad input, division by zero, index out of range, a host function threw | `division by zero` |

Both derive from `std::runtime_error`, so `what()` gives the message.

```cpp
try {
    auto rules = jet::Program::parse(uploaded);
} catch (const jet::Error& e) {
    reject_upload(e.what());
}
```

## Validating rules in an editor

`jet::validate` checks a program without throwing and returns every problem,
so a rule builder can underline them all at once. `jet::validate_text` does
the same for JSON text.

```cpp
std::vector<jet::Problem> problems = jet::validate(rules_json, fns);   // empty when the rules are fine
for (const auto& p : problems)
    std::cout << p.path << ":" << p.line << ":" << p.column << " " << p.message << "\n";
nlohmann::json report = nlohmann::json::array();
for (const auto& p : problems) report.push_back(p.to_json());   // same shape as every other runtime
```

`jet::Error`, thrown by loading, carries the first one as `problem` and all of
them as `problems`. The codes are listed in
[SPEC.md](../../SPEC.md#validation).

## Your own functions

Register functions with a name, a signature and a callable. Arguments arrive
as a JSON array, and the function returns JSON of the declared result type.
Rules call them like methods (`email.matches('...')`) or like functions
(`matches(email, '...')`).

```cpp
#include <regex>

jet::Functions fns;
fns.add("matches", "string, string -> bool", [](const nlohmann::json& args) -> nlohmann::json {
    return std::regex_search(args[0].get<std::string>(), std::regex(args[1].get<std::string>()));
});
fns.add("fetch", "string -> json", [](const nlohmann::json& args) -> nlohmann::json {
    return http_get_json(args[0].get<std::string>());   // untyped data, picked apart by the rules
});

try {
    auto rules = jet::Program::parse(rules_text, fns);
} catch (const jet::Error& e) {
    report(e.what());   // e.g. a call with the wrong argument types
}
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs. A function can't replace a built-in.

## Types at the boundary

| Jet | JSON in | JSON out |
|---|---|---|
| `bool` | `true` / `false` | same |
| `int` | whole number (up to 2^53) | number |
| `double` | any number | number |
| `string` | string | string |
| `list<T>` | array | array |
| record | object with the declared fields | object |
| `json` | anything, `null` included | as is |

Inputs with a default (`"bool = false"`) may be left out.

## Building from source

The header is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally:

```sh
npm run test:cpp     # generate jet.hpp, build the conformance runner, run it
```
