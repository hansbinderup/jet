# Jet for C++

A single header, `jet.hpp`, for C++17, with no dependencies. It reads and
writes JSON itself, and works next to whichever JSON library your app uses.

## Install

Each [release](https://github.com/hansbinderup/jet/releases) has a CMake
package, `jet-cpp-X.Y.Z.tar.gz`, with one target: `jet::jet`. It brings the
include path and C++17 with it.

**FetchContent** (no package manager needed):

```cmake
include(FetchContent)
set(JET_VERSION 0.8.0)  # x-release-please-version
FetchContent_Declare(jet URL https://github.com/hansbinderup/jet/releases/download/v${JET_VERSION}/jet-cpp-${JET_VERSION}.tar.gz)
FetchContent_MakeAvailable(jet)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE jet::jet)
```

**Installed, with find_package**: unpack the tarball, then

```sh
cmake -S jet-cpp-X.Y.Z -B build && cmake --install build --prefix /usr/local
```

```cmake
find_package(jet REQUIRED)
target_link_libraries(app PRIVATE jet::jet)
```

When you ask for a version, such as `find_package(jet 1.2)`, any 1.x from 1.2
on matches, since only a major release breaks things.

**Without CMake**: download [`jet.hpp`](https://github.com/hansbinderup/jet/releases/latest/download/jet.hpp),
and put it on your include path as `jet/jet.hpp`.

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

Two libraries in one program can each bring their own release of Jet: the
classes are in a namespace of their release, and `jet::Program` finds the right
one. So include the header instead of declaring Jet's classes yourself: `namespace
jet { class Program; }` names another class.

## Load and evaluate

```cpp
#include <jet/jet.hpp>

// Load once: parses and type-checks the rules.
// Throws jet::Error if the rule is broken.
jet::Program rules = jet::Program::parse(rules_text);   // or jet::Program(jet::Json)

// Evaluate as often as you like. Throws jet::RuntimeError on bad inputs.
jet::Json inputs = {{"orders", jet::Json::array()}, {"country", "DK"}};
jet::Json out = rules.evaluate(inputs);                 // {"fee": 39, "total": 0}
int fee = out["fee"].get<int>();

// The same with JSON text in and out.
std::string text = rules.evaluate_text(R"({"orders": [], "country": "DK"})");
```

> [!WARNING]
> `jet::Program` throws `jet::Error` if the rule is broken, and `evaluate` throws
> `jet::RuntimeError` if the inputs are bad. [Errors](#errors) shows how to catch both.

Each call returns what it was given: `evaluate` takes and returns a
`jet::Json`, `evaluate_text` JSON text. If your inputs are text already, use
`evaluate_text`: it reads them straight into the rule's types, which is
faster than parsing them first. `rules.input_names()` and `rules.output_names()` list what
the program expects and returns, in the order it declares them.

A `Program` is immutable after loading, so one instance can be shared between
threads.

## JSON values

`jet::Json` holds inputs and outputs. It is null, a bool, a 64-bit int, a
double, a string, an array or an object, and an object keeps the order of its
members.

```cpp
jet::Json order = {{"sku", "A-100"}, {"price", 19.95}};   // braces make an object
order["qty"] = 2;                                         // adds a member
jet::Json orders = jet::Json::array({order});

double price = orders[0]["price"].get<double>();
for (const jet::Json& o : orders)                         // an array's elements
    for (const auto& [key, value] : o.items())            // an object's members
        std::cout << key << " = " << value.dump() << "\n";

if (const jet::Json* note = order.find("note"))           // nullptr if there is none
    std::cout << note->string() << "\n";
```

`jet::Json::parse(text)` and `dump()` convert from and to JSON text. Reading a
value as a type it doesn't hold, an element or member that isn't there, and
text that isn't JSON throw `jet::JsonError`.

### With your own JSON library

Text works with any library: give `evaluate_text` what yours writes, and let
it parse what comes back. With nlohmann/json, for example:

```cpp
nlohmann::json out = nlohmann::json::parse(rules.evaluate_text(inputs.dump()));
```

[This example](../../examples/nlohmann-json/main.cpp) does the same with structs of your own. It also has
[a mapping](../../examples/nlohmann-json/jet_nlohmann.hpp) you can copy into your app, which
converts the values directly instead of going through text. That is a little
faster for small inputs. For long lists, text is the faster way.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Exception | From | Means | What to do |
|---|---|---|---|
| `jet::Error` | `jet::Program` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. In code, use the error's code: the texts can change in any release. |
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
jet::Json report = jet::Json::array();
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

jet::Functions fns;   // add throws jet::Error, see Errors
fns.add("matches", "string, string -> bool", [](const jet::Json& args) -> jet::Json {
    return std::regex_search(args[0].get<std::string>(), std::regex(args[1].get<std::string>()));
});
fns.add("fetch", "string -> json", [](const jet::Json& args) -> jet::Json {
    return jet::Json::parse(http_get(args[0].get<std::string>()));   // untyped data, picked apart by the rules
});

auto rules = jet::Program::parse(rules_text, fns);
```

Mistakes surface as early as they can:

* **When you register it:** `add` checks the name and the signature. A name that is built into Jet, or a
  signature it can't read, is a `jet::Error` with the code `invalid_function`.
* **When a rule loads:** calls are checked against the signatures, so one with
  the wrong argument types is rejected before anything runs.
* **When a rule runs:** a function that throws fails the call with a `jet::RuntimeError`.

[Errors](#errors) shows how to handle both.

## Compiling rules for micro-jet

`jet::to_bytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a server in C++ can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is a header of its own, so an app that only evaluates rules never includes it.

```cpp
#include <jet/bytecode.hpp>

// For microjet_load_bytecode on the device
std::vector<std::uint8_t> bytes = jet::to_bytecode(rules_text);

// With host functions, and for a device built with fewer features
auto small = jet::to_bytecode(rules_text, functions, jet::Target::numeric);
```

* **Rule:** pass the JSON text. The bytecode records its hash, and numbers records and inputs in the order the text declares them.
* **Host functions:** pass them as the devices register them, with the same
  signatures. They are never called.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or a `jet::Target` with `doubles`, `strings`, `lists`, `dates` and `host_functions`.
* **Errors:** throws `jet::Error`, as loading does. The code is `unsupported`
  when the device can't run the rule: it uses a `json` value, or a feature the
  target leaves out, which the message names.
* **Release:** compile for the micro-jet release your devices run. They refuse
  bytecode from another one.

Every runtime writes the same bytes. [Bytecode](bytecode.md) covers loading them
on the device.

## Types at the boundary

| Jet | JSON in | JSON out |
|---|---|---|
| `bool` | `true` / `false` | same |
| `int` | a whole number (64-bit), such as `3` or `3.0` | number |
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
