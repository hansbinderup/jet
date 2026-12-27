# Introduction

Jet is a small, typed expression language that lives inside JSON. You write a
rule as a JSON object: the **inputs** it takes, a few named **steps** that
read like code, and the **outputs** to return. Every runtime loads that JSON
directly and evaluates it. There is no compile step and no build server, so a
rule can be edited in the cloud and sent to a device while it runs. Jet runs
everywhere: in the browser, on servers, and on microcontrollers with
[micro-jet](../languages/micro.md), with the same answer in each.

```json
{
  "jet": "0.1",
  "types":  { "Order": { "price": "double", "qty": "int" } },
  "inputs": { "orders": "list<Order>", "country": "string", "is_member": "bool = false" },
  "steps": {
    "total":       "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship":   "is_member || total >= 500",
    "fee":         "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
}
```

```json inputs
{ "orders": [{ "price": 120, "qty": 2 }, { "price": 45.5, "qty": 1 }], "country": "DK" }
```

Press **Try it** on any rule in these docs to open it in the playground with
its inputs, then change either side and watch the outputs update.

> **Load once, evaluate many.** Both steps are fast. Loading a rule parses and
> type checks it, which takes tens to hundreds of microseconds. Evaluating the
> loaded rule takes a few. The rule stays the same while the data changes: an
> app loads each rule once, when it arrives, then evaluates it on every new
> sensor reading, request or form change. [How Jet runs](how-jet-runs.md) shows the pattern, and
> [Use cases](use-cases.md) shows where it fits.

## Why Jet

- **Reads like code, not like a syntax tree.** `total >= 500` instead of `{">=": [{"var": "total"}, 500]}`.
- **Caught at upload, not in the field.** Rules are type-checked when they load, so a typo fails right away with `steps.total, column 12: unknown name 'qty'`.
- **The same answer everywhere.** Every runtime passes one shared conformance suite.
- **One file per language.** Drop in a single header or module. No other dependencies, apart from nlohmann/json for C++.
- **Editor friendly.** `validate()` returns every problem at once, with line, column and a "did you mean" hint.
- **Extensible.** Register your own functions (regex, lookups, HTTP data) with a typed signature.

## What's in the language

| | |
|---|---|
| **Types** | `bool`, `int`, `double`, `string`, `list<T>`, your own records, and `json` for untyped data |
| **Logic** | `if … then … else`, `c ? a : b`, `&&`, `\|\|`, `!`, `in`, `??` fallback for missing data |
| **Arithmetic** | `+ - * / %`, comparisons, list `+` |
| **Lists** | `map`, `filter`, `all`, `any`, `count`, `sum`, `avg`, `min`, `max`, `sort_by`, `distinct`, `join`, lambdas `x => …` and more |
| **Strings** | `length`, `upper`, `lower`, `trim`, `contains`, `starts_with`, `replace`, `split`, `+` and more |
| **Math** | `abs`, `min`, `max`, `clamp`, `floor`, `ceil`, `round`, `round(x, n)`, `pow`, `sqrt` |
| **Dates** | `time('2026-12-18T09:30Z')`, `date`, `datetime`, `year` … `weekday`, `add_days`, `add_months`, `days_between` |
| **Your functions** | Typed host functions, e.g. `email.matches('^.+@')` |

The [reference](#reference) lists every function with its signatures.

## Runtimes

| Language | Package | Install | Guide |
|---|---|---|---|
| JavaScript | [@jet-lang/runtime](https://www.npmjs.com/package/@jet-lang/runtime) | `npm install @jet-lang/runtime` | [JavaScript](../languages/javascript.md) |
| Python | [jet-lang-runtime](https://pypi.org/project/jet-lang-runtime/) | `pip install jet-lang-runtime` | [Python](../languages/python.md) |
| C++17 | [jet-cpp](https://github.com/hansbinderup/jet/releases/latest) | CMake target `jet::jet` | [C++](../languages/cpp.md) |
| .NET | [JetLang.Runtime](https://www.nuget.org/packages/JetLang.Runtime) | `dotnet add package JetLang.Runtime` | [.NET](../languages/csharp.md) |
| Rust | [jet-lang-runtime](https://crates.io/crates/jet-lang-runtime) | `cargo add jet-lang-runtime` | [Rust](../languages/rust.md) |
| Kotlin and Java, on Android and the JVM | [jet-lang-runtime](https://central.sonatype.com/artifact/io.github.hansbinderup/jet-lang-runtime) | `implementation("io.github.hansbinderup:jet-lang-runtime:<version>")` | [Kotlin](../languages/kotlin.md) |
| Swift, on iOS, macOS and Linux | [Jet](https://github.com/hansbinderup/jet) | `.package(url: "https://github.com/hansbinderup/jet", from: "<version>")` | [Swift](../languages/swift.md) |
| Dart, and Flutter on every platform | [jet_lang_runtime](https://pub.dev/packages/jet_lang_runtime) | `flutter pub add jet_lang_runtime` | [Dart](../languages/dart.md) |
| C99, for microcontrollers | [jet-micro](https://github.com/hansbinderup/jet/releases/latest) | Zephyr module, or CMake target `microjet::microjet` | [micro-jet](../languages/micro.md) |

The [Use in your app](#use) page shows the same programs side by side in each
language.

## Where next

- [Your first rule](first-rule.md) walks through inputs, steps, lists and errors.
- [How Jet runs](how-jet-runs.md) and [Use cases](use-cases.md) show how apps use Jet.
- The [language specification](../../SPEC.md) has the exact rules for every type and operator.
- The [examples](#examples) are worked rules you can edit and share.
