# Fuzzing

Rules are uploaded to apps at runtime, so a runtime must survive any program
and any inputs: it may reject them, but never crash, hang or throw the wrong
kind of error. Each runtime has a fuzzer that checks this with random input,
built from real rules and mutated by [libFuzzer](https://llvm.org/docs/LibFuzzer.html) (Dart has a
small mutator of its own).

```sh
scripts/fuzz.sh cpp 60   # runtime, seconds
scripts/fuzz.sh "cpp c-micro" 60   # several at the same time
scripts/fuzz.sh compare 60   # the same rules in every runtime, comparing their answers
```

CI runs every fuzzer for a minute on each pull request (`.github/workflows/fuzz.yml`).
To fuzz for longer, run the **Fuzz** workflow by hand from the Actions tab
and set the number of seconds, up to 19800 (5.5 hours, since GitHub stops a hosted job
after 6 hours).

## The contract

Every harness checks the same four things, so a bug found in one runtime is
a bug in the same terms everywhere:

1. `validate` never throws, whatever the bytes.
2. Loading a program throws only the runtime's load error (`jet::Error`,
   `JetError`, `JetException`; an `Err` in Rust).
3. `validate` reports no problems exactly when loading succeeds.
4. `evaluate` throws only the runtime's runtime error.

On top of that, the C++ fuzzer runs under AddressSanitizer and
UndefinedBehaviorSanitizer and the Rust one under AddressSanitizer with
overflow checks, so memory errors, undefined behaviour and panics count too.
The C++ and Rust harnesses also check the runtime's own JSON reader against nlohmann/json
and serde_json, which only the fuzzers use: both must accept the same text and read the same value
(the runtime refuses more than 512 levels of nesting), and
evaluating inputs given as text must give the same result or error as parsing them first.
micro-jet's harness also checks it against the C++ runtime: a rule
micro-jet loads must load there too, a rule micro-jet rejects must be
rejected there too (unless micro-jet's reason is `unsupported` or a buffer
that is too small), and when both evaluate the outputs must match. It also evaluates each rule again in a small arena, which must
fail cleanly or give the same result.
One run is also used again and again, in a buffer and with an allocator: its
inputs are replaced, set wrong and corrected, and every answer must be what a
fresh run with the same inputs gives. ASan alone doesn't see one input
overwrite another inside the arena; the different answer shows it.
micro-jet's bytecode has a harness of its own, `c-micro-bytecode`: bytes that
start with `JETB` must load or be refused cleanly, from any buffer size, and any
other input is a rule that must compile, load back from bytecode and evaluate
exactly as it does from JSON. A third kind, `0xBC`, a 16-bit length, bytecode
and inputs, is bytecode the harness also evaluates when it loads: the loader
verifies the code (`MICROJET_VERIFY`), so damaged bytecode that loads must run
without a crash, a hang or a read outside its buffers. Its seeds are the shared
ones plus each compiled to bytecode with its inputs.
The Kotlin, Swift and Dart harnesses also compile every rule that loads to bytecode, which may only
fail with `unsupported`. The Swift one runs under AddressSanitizer.
Every harness registers the same host functions (`limit`, `count_keys`,
`bad_result`, `boom`), so rules that call them load everywhere.

## Comparing the runtimes

The harnesses above look for crashes, hangs and the wrong kind of error, one runtime at a time. A runtime
that gives a wrong answer passes them. `compare/compare.py` looks for that: it runs the same rules in every
runtime, and each must give the same outputs, the same runtime error or the same list of problems, down
to the message and the column.

The shared seeds run first, and then three kinds of random rules in turn:

* **Valid rules** (`compare/rules.py`). They follow the types in `spec/jet.spec.json`, so they load and get to the
  operators, and a new operator is used without a change there.
* **Broken rules** (also `compare/rules.py`), with one or more things wrong: a syntax error, a wrong type, a misspelt name, a
  cycle, a bad section, too much nesting, text that isn't JSON, or inputs that don't fit. Every runtime must
  report the same problems at the same places. The run ends with the messages of `spec/messages.json` that never came up, if any.
* **Rules with a known answer** (`compare/laws.py`), for bugs that every runtime has, which look like agreement.
  For each overload it has a small model written from SPEC.md, such as "`sort` gives the same elements in ascending order", and what it must fail
  with. A few more cover what isn't one operator, such as `&&` leaving out its right side. Valid rules
  help here too: some have each step twice, the second time with every operand in parentheses, `if` for
  `?:` and `f(x)` for `x.f()`, which must not change the answer.

When runtimes disagree, the rule is cut down as far as possible and printed with what each runtime said:

```
The runtimes disagree, saved as build/fuzz/crashes/compare-2b8c815a:
  steps: {"a": "pow(2, 60)"}
  outputs: ["a"]
  with: {}
  -> python, rust, csharp, kotlin, swift, dart: {"outputs": {"a": 1152921504606846976}}
  -> cpp: {"error": "integer overflow"}
```

A rule that breaks a law is shown the same way, with what the answer should be: `Every runtime breaks
law_sort_int: the answer is [1, 2]`.

`python3 fuzz/compare/compare.py --replay <file>` runs a saved case again and shows every answer,
`--seed N` makes the same rules again, and `--runtimes js,rust` compares only those (and Python). On a new runtime, add
a small program to `compare/runners/`; `compare.py` explains what it reads and writes.

A few differences are allowed, and `compare.py` says why at each:

* JavaScript's ints end at 2^53. It is compared with the Python runtime with its limit set there.
* The last digit of a rounded `pow` depends on the platform's math library, so rules with one aren't
  compared in JavaScript, Dart and Kotlin.
* micro-jet has shorter messages and stops at the first problem, so only the kind of error and the step are compared.
  It also checks an input that is there twice both times, where the others only see the last.
* The reason after "not valid JSON" comes from each platform's own parser, and so does what it does with half a
  surrogate pair (`"\ud83c"`), with a number too large for a double (`1e999`), with an input written as `-0` instead of `-0.0`,
  and with text nested past 500 levels.
* A C++ runtime error ends at a NUL character, because `what()` is a C string.

## Input format

One input is the program's JSON text, optionally followed by a NUL byte and
the inputs as JSON text (`{}` when there is no NUL). The same files work for
every fuzzer.

`make-seeds.py` writes the starting corpus to `build/fuzz/seeds/`: one file
per program and inputs pair from `conformance/cases/`, `demo/examples/` and
`examples/`, plus everything in `regressions/`. It also writes
`build/fuzz/jet.dict`, the keywords, operators and method names from the
spec, which libFuzzer splices into inputs.

## When a fuzzer finds a bug

The input is saved as `build/fuzz/crashes/<lang>-crash-<sha1>` (in CI, as the
`fuzz-crash-...` artifact of the job). Replay it by passing the file instead of the
corpus directories, for example
`build/fuzz-cpp/fuzz-cpp build/fuzz/crashes/cpp-crash-...`.

Fix the bug, add a conformance case if the behaviour is part of the
language, and copy the input into `regressions/` with a name that says what
it was. Keep it under 4 KB (the fuzzers' `-max_len`). Every fuzzer runs every
regression before it starts mutating.

## Per runtime

| Runtime | Harness | Engine | Needs |
|---|---|---|---|
| C++ | `cpp/fuzz.cpp` | libFuzzer, ASan, UBSan | clang |
| micro-jet | `c-micro/fuzz.cpp` | libFuzzer, ASan, UBSan | clang |
| micro-jet bytecode | `c-micro-bytecode/fuzz.cpp` | libFuzzer, ASan, UBSan | clang |
| JavaScript | `js/fuzz.js` | [Jazzer.js](https://github.com/CodeIntelligenceTesting/jazzer.js) | Node.js 20+ (installed by the script) |
| Python | `python/fuzz.py` | [Atheris](https://github.com/google/atheris) | `pip install atheris` |
| C# | `csharp/Program.cs` | [SharpFuzz](https://github.com/Metalnem/sharpfuzz) and libfuzzer-dotnet | .NET 8 SDK, clang (the script installs SharpFuzz and builds libfuzzer-dotnet) |
| Kotlin | `kotlin/src/Fuzz.kt` | [Jazzer](https://github.com/CodeIntelligenceTesting/jazzer) | Gradle and JDK 17+ (Gradle downloads Jazzer) |
| Swift | `swift/fuzz.swift` | libFuzzer, ASan | the Swift toolchain on Linux |
| Dart | `dart/fuzz.dart` | its own mutator, without coverage: there is no libFuzzer for Dart | the Dart SDK |
| All, compared | `compare/compare.py` | its own rule generator, without coverage | every runtime's toolchain (no fuzzing tools) |
| Rust | `rust/fuzz_targets/jet.rs` | [cargo-fuzz](https://github.com/rust-fuzz/cargo-fuzz), ASan | nightly Rust, `cargo install cargo-fuzz` |

The corpus each fuzzer grows is kept in `build/fuzz/corpus-<lang>`; CI
caches it, so coverage builds up from run to run.
