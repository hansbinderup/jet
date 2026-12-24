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
set(JET_VERSION 0.7.0)  # x-release-please-version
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
// Throws jet::Error if the rule is broken.
jet::Program rules = jet::Program::parse(rules_text);   // or jet::Program(nlohmann::json)

// Evaluate as often as you like. Throws jet::RuntimeError on bad inputs.
nlohmann::json inputs = {{"orders", nlohmann::json::array()}, {"country", "DK"}};
nlohmann::json out = rules.evaluate(inputs);            // {"fee": 39, "total": 0}
```

> [!WARNING]
> `jet::Program` throws `jet::Error` if the rule is broken, and `evaluate` throws
> `jet::RuntimeError` if the inputs are bad. [Errors](#errors) shows how to catch both.

`rules.evaluate_text(inputs_text)` takes the inputs as JSON text.
`rules.input_names()` and `rules.output_names()` list what the program expects
and returns. Load with `parse` if the order of the inputs matters:
`nlohmann::json` sorts an object's keys, so a program loaded from one gives its
input names in alphabetical order.

A `Program` is immutable after loading, so one instance can be shared between
threads.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Exception | From | Means | What to do |
|---|---|---|---|
| `jet::Error` | `jet::Program` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. |
| `jet::RuntimeError` | `evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function threw | Fail this call only. The program is fine and can evaluate the next inputs. |

Both derive from `std::runtime_error`, so `what()` gives the message.

```cpp
// Loading: the rule is wrong. Reject it and keep the version you have.
try {
    rules = jet::Program::parse(text);
} catch (const jet::Error& e) {
    report(e.what());   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
try {
    return rules.evaluate(inputs);
} catch (const jet::RuntimeError& e) {
    report(e.what());   // division by zero
}
```

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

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
types is rejected before anything runs: that is a load error. A function that
fails during `evaluate` causes a runtime error. [Errors](#errors) covers both. A function can't replace a built-in.

## Compiling rules for micro-jet

`jet::to_bytecode`, in a header of its own, compiles a program to
[micro-jet](bytecode.md) bytecode, so a server in C++ can send devices
rules they load without parsing or type checking (format in
[SPEC.md](../../SPEC.md#10-bytecode-optional)). An app that only evaluates
rules never includes it.

```cpp
#include <jet/bytecode.hpp>

std::vector<std::uint8_t> bytes = jet::to_bytecode(rules_text);  // load it on the device with microjet_load_bytecode
```

Pass the JSON text: the bytecode records its hash, and numbers records and
inputs in the order the text declares them. A rule that calls host functions
needs them passed as the devices register them, with the same signatures:
`jet::to_bytecode(rules_text, functions)` (they are never called).

It throws `jet::Error` like loading for a program with problems, and with the
code `unsupported` for one micro-jet can't run, such as one with a `json`
value. `jet::to_bytecode(rules_text, jet::Target::numeric)`
compiles for a micro-jet built with fewer features (a preset, or a
`jet::Target` with `doubles`, `strings`, `lists`, `dates` and
`host_functions`), and throws `unsupported`, naming the feature, for a rule
that needs one the device leaves out. Compile for the micro-jet release your
devices run: they refuse bytecode from another release. The output is the
same, byte for byte, as the other runtimes'.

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
