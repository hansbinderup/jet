# Jet for C++

A single header, `jet.hpp`, for C++17. Its only dependency is
[nlohmann/json](https://github.com/nlohmann/json) (tested with 3.12).

## Install

Download [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp)
from the latest release and put it on your include path, for example as
`include/jet/jet.hpp`. Make sure nlohmann/json is available too.

With CMake, the simplest setup is:

```cmake
include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz)
FetchContent_MakeAvailable(json)

add_executable(app main.cpp)
target_include_directories(app PRIVATE include)      # where jet/jet.hpp lives
target_link_libraries(app PRIVATE nlohmann_json::nlohmann_json)
target_compile_features(app PRIVATE cxx_std_17)
```

## Load and evaluate

```cpp
#include <jet/jet.hpp>

// Load once: parses and type-checks the rules.
jet::Program rules = jet::Program::parse(rules_text);   // or jet::Program(nlohmann::json)

// Evaluate as often as you like.
nlohmann::json inputs = {{"orders", nlohmann::json::array()}, {"country", "DK"}};
nlohmann::json out = rules.evaluate(inputs);            // {"fee": 39, "total": 0}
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

auto rules = jet::Program::parse(rules_text, fns);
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
