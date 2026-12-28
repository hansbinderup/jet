# Working on Jet

Users only ever see the generated single-file runtimes (`jet.hpp`, `jet.js`,
`jet_runtime.py`, `Jet.cs`, `jet.rs`, `Jet.kt`, `Jet.swift`,
`jet.dart`).
This repository is how they are made:

```
spec/jet.spec.json      what every operator and method means: token, precedence, signatures
spec/messages.json      every error message and its error code
spec/bytecode.json      the numbers in micro-jet bytecode: instructions, types, features
langs/<lang>/ops.*      how <lang> implements them: one ordinary, tagged function per overload
langs/<lang>/*.in       the rest of that runtime: parser, type checker, evaluator, JSON in/out
langs/<lang>/pack.json  small glue: how to call an op and convert arguments in <lang>
generator/              turns all of the above into dist/<lang>/...
conformance/cases/      test cases every runtime must pass
```

```mermaid
flowchart LR
  spec["spec/jet.spec.json<br/>every operator and its types"] --> gen
  packs["langs/&lt;lang&gt;/<br/>tagged functions + core"] --> gen
  gen["generator/"] --> hpp["jet.hpp"]
  gen --> js["jet.js"]
  gen --> py["jet_runtime.py"]
  gen --> cs["Jet.cs"]
  gen --> rs["jet.rs"]
  gen --> kt["Jet.kt"]
  gen --> sw["Jet.swift"]
  gen --> da["jet.dart"]
  gen --> more["…"]
  cases["conformance/cases"] -. tests .-> hpp & js & py & cs & rs & kt & sw & da
```

- **Adding an operator** means one spec entry and one tagged function per language.
- **Adding a language** means a new `langs/<lang>/` and a conformance runner.

Setup: Python 3.9+, Node.js 20+, CMake and a C++17 compiler, the .NET 8 SDK or newer, Rust 1.70 or newer, Gradle 8 with JDK 17 or newer, Swift 5.9 or newer, and Dart 3.0 or newer.

```sh
npm run test:js     # generate jet.js and run the conformance suite
npm run test:cpp    # generate jet.hpp (with #line mapping) and run the suite
npm run test:python # generate jet_runtime.py and run the suite
npm run test:csharp # generate Jet.cs (with #line mapping) and run the suite
npm run test:rust   # generate jet.rs and run the suite
npm run test:kotlin # generate Jet.kt and run the suite
npm run test:swift  # generate Jet.swift and run the suite
npm run test:dart   # generate jet.dart and run the suite
npm run test:dart-web # the same suite, compiled to JavaScript and to WebAssembly
npm run test:c-micro # generate microjet.h (micro-jet, for microcontrollers) and run the suite
```

micro-jet (`langs/c-micro`) implements a subset of Jet, listed in
`spec/micro.json`. It only has to implement the overloads listed there, and the
generator checks that every call whose types it supports resolves to one of
them. Its conformance runner counts the cases that need more as unsupported.

Its optional features (`MICROJET_DOUBLES`, `MICROJET_STRINGS`, `MICROJET_LISTS`,
`MICROJET_DATES`) are declared in `spec/bytecode.json`: the generator puts
every overload whose signature needs one, and its resolve table row, inside
`#if`. Helpers in `ops.c` that only those overloads use need their own `#if`;
`scripts/test-micro.sh` (CI runs it) builds every feature off on its own and
each preset with `-Werror`, so an unused helper shows up there.

`scripts/micro-size.sh` prints how much flash each preset takes on a few
microcontrollers (CI adds the table to the job summary); keep an eye on it when
you add to micro-jet.

Every runtime also has a fuzzer that throws random rules and inputs at it,
and CI runs the C++ suite under AddressSanitizer and UBSan. See
[fuzz/README.md](fuzz/README.md).

```sh
scripts/fuzz.sh cpp 60   # or c-micro, js, python, csharp, rust, kotlin, swift, dart; the number is seconds
scripts/fuzz.sh compare 60   # the same random rules in every runtime, which must give the same, right answers
```

A loaded program can evaluate on many threads at once, so nothing may be kept in it, or in a
global, while evaluating. `scripts/test-threads.sh` checks that with 64 threads (32 for Swift), under
ThreadSanitizer for C++, micro-jet, Rust and Swift. See
[conformance/README.md](conformance/README.md#threads).

```sh
scripts/test-threads.sh cpp rust   # or no names, for every runtime that shares programs between threads
```

`scripts/coverage.py` measures how much of each generated runtime the tests
run. CI puts the table in the job summary of every pull request (the `packages` job).

```sh
pip install coverage gcovr && rustup component add llvm-tools
scripts/coverage.py          # or name runtimes: scripts/coverage.py cpp js
```

Every build of the docs site publishes that and the total amount of fuzzing
(`scripts/fuzz-totals.py`, which adds up the Fuzz workflow's logs) under
`stats/`, with the README's statistics card (`scripts/stats-card.py`).

## Add an operator or method

Say you want `xs.max()` for lists of numbers.

**1. Describe it in `spec/jet.spec.json`**, under `methods`:

```json
{ "name": "max", "overloads": [
    { "id": "max_int",    "sig": "list<int> -> int",       "errors": ["empty list"] },
    { "id": "max_double", "sig": "list<double> -> double", "errors": ["empty list"] } ],
  "examples": [
    {"expr": "[4, 2, 8].max()", "result": 8},
    {"expr": "[1.5, 0.5].max()", "result": 1.5} ] }
```

The `id` is the name of the function every language must provide. Overloads
are tried in order, and an `int` argument may be promoted to `double`. The
generator works out type checking from the signatures. You don't touch any
type-checking code.

Every operator and method needs at least one example: an expression and the
result it gives. The Reference page shows them, and
`python3 generator/spec_examples.py` turns them into
`conformance/cases/spec-examples.json`, so every runtime checks them.
Examples may read the json input `order` from `example_inputs`. `npm run
test:js` fails if you forget to regenerate the case file.

**2. Implement it in every `langs/*/ops.*`**, tagged with the id:

```cpp
// langs/cpp/ops.hpp
// jet:op max_int
inline std::int64_t max_int(const List& xs) {
    if (xs.empty()) fail(msg::empty_list("max"));
    std::int64_t m = xs[0].as_int();
    for (const auto& x : xs) m = std::max(m, x.as_int());
    return m;
}
```

```js
// langs/js/ops.js
// jet:op max_int
function max_int(xs) {
  if (xs.length === 0) fail(Msg.empty_list("max"));
  return Math.max(...xs);
}
```

The comment at the top of each `ops` file lists how Jet types arrive as
arguments in that language. Error messages come from `spec/messages.json` (see
[below](#add-or-change-an-error-message)). These are normal source files, so your IDE
understands them, except for `Msg`, which only exists once generated. Anything between `jet:ide-only:begin` and
`jet:ide-only:end` exists only for the IDE and is dropped when generating.

The generator counts what goes into every operator as [work](SPEC.md#work): each item of a list, and text. If yours
does more than read its arguments once, such as comparing all pairs, set `"work": "own"` on the overload and count
the rest in each implementation (see `replace`). If it doesn't read the whole list, as `first`, set `"work": "free"`.

**3. Add conformance cases** in `conformance/cases/`, for example
`max.json` with a few inputs, an empty-list error case, and a
`compile_error` case for `['a'].max()`. Also add what the answer must be to `MODELS` in
`fuzz/compare/laws.py`, written from SPEC.md; the comparing fuzzer stops and names an overload without one.

**4. Run `npm run test:js`, `npm run test:cpp`, `npm run test:python`, `npm run test:csharp`, `npm run test:rust`, `npm run test:kotlin`, `npm run test:swift` and `npm run test:dart`.** If a language is missing
the implementation, the generator stops and names it. Commit the files that `test:swift` updates in
`packages/swift/Sources`:

```
error: langs/js/ops.js: no implementation tagged for max_double
```

## Add or change an error message

Every message is in `spec/messages.json`, once for all languages:

```json
"unknown_name": { "unknown_name": "unknown name '{name}'" }
```

The generator writes a function per message into each runtime, and the code
calls it: `Msg.unknown_name(a.name)` in most languages, `msg::unknown_name(...)`
in C++ and Rust, `_Msg.unknown_name(...)` in Python. Parameters come in the
order they first appear in the text; `{size:int}` is an integer.

- `load`: problems in a program, grouped by error code (SPEC.md, "Validation").
  These functions return the code with the text.
- `runtime`: errors while evaluating.
- `bytecode`: why a rule can't become bytecode.

To change a wording, edit that file. To add a message, add it there and call it
in every language: the generator stops if a language calls a message that
doesn't exist, or doesn't use one that does. If a language has no use for
one, say why in `unused_messages` in its `pack.json`. micro-jet has its own,
shorter messages.

## Change the bytecode

Every number in micro-jet's bytecode is in `spec/bytecode.json`. micro-jet and
the bytecode compilers get their constants from it, with a slot such as
`@@BYTECODE:instructions@@` that writes one line per member as
`"bytecode"` in the pack's `formats` says. The generator stops if the instruction
table in SPEC.md says something else. Add new instructions at the end: devices
in the field hold bytecode with the old numbers.

## Add a language

Copy the JavaScript pack (the smallest) and translate it:

1. **`langs/<lang>/ops.*`**: one tagged function per overload in the spec.
2. **`langs/<lang>/<file>.in`**: the core. It must:
   * tokenize and parse expressions (precedence climbing driven by the
     generated `@@BINARY@@` and `@@UNARY@@` tables)
   * declare the `Op` enum from `@@OP_ENUM@@`: one named constant per
     overload (`Op.add_int`, `Op::add_int`), which the resolve table and the
     evaluator use instead of bare numbers
   * type-check by building a key such as `binary:+(int,double)` and looking it
     up in `@@RESOLVE@@`, then applying the result rule (`$0`, `el$0`,
     `join$0$1`, `list$fn`, or a literal type). See `generator/resolve.py`.
   * order steps by dependency and reject circular references
   * cap nesting at `@@MAX_DEPTH@@` levels: expressions, types and input
     data (see "Limits" in SPEC.md), so no rule can exhaust the stack
   * count work and stop at `@@MAX_WORK@@`, or the limit the app sets (see "Work" in SPEC.md)
   * validate inputs, evaluate (the generated `@@EVAL_CASES@@` calls your
     ops), and convert outputs back to JSON
3. **`langs/<lang>/pack.json`**: the template and output names, plus a few
   format strings that tell the generator how to call an op, pass a lazy or
   lambda argument, write an `Op` enum member (`op_enum`) and refer to one
   (`op_ref`), and extract `bool/int/double/string/list` from a runtime
   value. `messages` says how a function that makes an error message looks
   (`@@MESSAGES@@`), and `bytecode` how a bytecode constant does. `work` wraps an
   argument in the call that counts it: `items` for a list, `text` for a string, `texts` for a list of
   strings; `own` is what an op gets to count more itself. `bools`
   sets how `true` and `false` are written (Python: `True`, `False`). A slot that starts an indented template line is indented as a
   block, so a pack can splice `ops` into a function body (the Python pack
   does this to keep its ops private).
   * offer everything in the table under "Runtime API" in SPEC.md, and add
     its names there
4. **A conformance runner** under `conformance/` that loads every case,
   compares outputs (numbers by value) and checks the API, as listed in
   [conformance/README.md](conformance/README.md#what-a-runner-checks). Add it to CI.
5. **An entry in `scripts/coverage.py`** that measures the runner's coverage.
6. **A fuzz harness** under `fuzz/<lang>/` that checks the shared contract
   (see [fuzz/README.md](fuzz/README.md)), and a case for it in
   `scripts/fuzz.sh` and `.github/workflows/fuzz.yml`. Add a runner to
   `fuzz/compare/runners/` too, so its answers are compared with the other runtimes'.

The new runtime is done when it passes every conformance case.

## Commit messages

PRs are rebase-merged, and releases are built from the commit messages on
`main`, so every commit uses [Conventional Commits](https://www.conventionalcommits.org/):

```
<type>[(scope)][!]: <description>
```

| Type | Use for | In the changelog | Bumps |
|---|---|---|---|
| `feat` | a new operator, method, API or package | Features | minor |
| `fix` | a bug fix | Bug fixes | patch |
| `perf` | faster, same behaviour | Performance | patch |
| `docs` | documentation only | Documentation | nothing |
| `refactor`, `test`, `build`, `ci`, `chore`, `style` | everything else | hidden | nothing |

Scopes are optional; use a language (`cpp`, `js`), `spec`, `generator`,
`sandbox` or `conformance` when it helps. Add `!` for a breaking change
(`feat(spec)!: ...`), or a `BREAKING CHANGE:` footer. Before 1.0 a breaking
change bumps the minor version, not the major.

CI checks every commit in a PR. Run the same check locally with
`scripts/check-commits.sh origin/main..HEAD`.

## Releasing

Releases are made by [release-please](https://github.com/googleapis/release-please)
(`.github/workflows/release.yml`, configured in `release-please-config.json`):

1. On each push to `main` it opens or updates a PR named **chore: release X.Y.Z**
   with the next version and the changelog so far.
2. Its checks also run the suites that most PRs skip: Swift on macOS and iOS
   (`apple.yml`) and `jet-cli` on every system (`cli.yml`). They run because
   the PR changes `version.txt`.
3. Merge that PR when you want to release. That tags `vX.Y.Z`, creates the
   GitHub release, and runs the publish job: it runs every suite, builds the
   packages (`npm run package`), attaches them to the release, and publishes
   them to npm, PyPI, NuGet, crates.io, Maven Central and pub.dev. Next to it,
   `.github/workflows/cli.yml` builds and tests `jet-cli` on Linux, macOS and
   Windows, and attaches it to the same release.

Every language and `jet-cli` are released together with one version, since they
all implement the same spec: `jet-cli` 0.8 goes with the 0.8 runtimes. The version lives in `version.txt`,
`packages/js/package.json`, `packages/python/pyproject.toml`,
`packages/csharp/JetLang.Runtime.csproj`, `packages/rust/Cargo.toml`
(and the example next to it), `packages/kotlin/build.gradle.kts`, `packages/dart/pubspec.yaml`, `packages/cpp/CMakeLists.txt`,
`packages/vcpkg/jet-lang/vcpkg.json` and the CMake
snippet in `docs/languages/cpp.md`, the Gradle ones in
`docs/languages/kotlin.md` and `packages/kotlin/README.md` and the ones in `docs/languages/swift.md` and `docs/tools/jet-cli.md`; release-please updates all of them, so
don't edit them by hand. To force a version, add a `Release-As: 1.0.0`
footer to a commit.

Release assets:

| File | What |
|---|---|
| `jet.hpp` | C++ single header |
| `jet-cpp-X.Y.Z.tar.gz` | C++ CMake package (`jet::jet`), for FetchContent, find_package, vcpkg |
| `jet-vcpkg-port-X.Y.Z.tar.gz` | vcpkg port `jet-lang` for that tarball, its SHA512 filled in (for `--overlay-ports`) |
| `jet.js` | JavaScript single module |
| `jet-lang-runtime-X.Y.Z.tgz` | the npm package, as published |
| `jet_runtime.py` | Python single module |
| `jet_lang_runtime-X.Y.Z-py3-none-any.whl`, `jet_lang_runtime-X.Y.Z.tar.gz` | the PyPI package (`jet-lang-runtime`), as published |
| `Jet.cs` | C# single file |
| `JetLang.Runtime.X.Y.Z.nupkg`, `JetLang.Runtime.X.Y.Z.snupkg` | the NuGet package and its symbols, as published |
| `jet.rs` | Rust single source file |
| `jet-lang-runtime-X.Y.Z.crate` | the crates.io crate, as published |
| `Jet.kt` | Kotlin single source file |
| `jet-lang-runtime-X.Y.Z.jar`, `jet-lang-runtime-X.Y.Z-sources.jar` | the Maven package, as published |
| `Jet.swift` | Swift single source file |
| `jet.dart` | Dart single library |
| `jet-dart-X.Y.Z.tar.gz` | the pub.dev package (`jet_lang_runtime`), as published |
| `jet-cli-linux-x64.tar.gz`, `jet-cli-linux-arm64.tar.gz`, `jet-cli-macos-arm64.tar.gz`, `jet-cli-macos-x64.tar.gz`, `jet-cli-windows-x64.zip` | [`jet-cli`](docs/tools/jet-cli.md#install), without a version in the name so that `releases/latest/download/` links keep working |
| `jet-cli-sha256.txt` | the checksums of the `jet-cli` files, which the install scripts check. The files and this one also have a signed [attestation](https://docs.github.com/en/actions/concepts/security/artifact-attestations) |

Packages are assembled from `packages/<lang>/` plus the generated runtime.
`npm run test:packages` builds them and checks that the small apps in
`packages/*/example` can install, compile and run against them. Building the
Python package needs `pip install build`, the NuGet package the .NET SDK,
the crate cargo, the Maven package Gradle, and the pub.dev package Dart. The Maven build also checks the compiled runtime
against Android 5's API, so it can't use something old phones don't have.

The Swift package is different: Swift installs packages from a repository's
tag, so `Package.swift` is in the root and the generated files in
`packages/swift/Sources` are committed. `npm run generate:swift` updates them,
and CI fails if they are out of date. Merging a release PR is all it takes to
publish.

`scripts/test-vcpkg.sh` then installs the vcpkg port (with the tarball you just
built) and builds the C++ example against it; it needs `VCPKG_ROOT`.

### One-time setup

- **Release PRs**: in the repository settings, under *Actions > General*,
  tick **Allow GitHub Actions to create and approve pull requests**.
  Release PRs are opened with the workflow token, so CI does not run on them;
  that is fine, since they only change versions and the changelog.
- **npm**: trusted publishing (no token) can only be set up for a package
  that exists, so the first publish needs a token:
  1. On npmjs.com, open your profile picture > **Access Tokens** >
     **Generate New Token**. Tick **Bypass two-factor authentication**, set
     **Permissions** to **Read and write (publish and stage)**, choose **Only
     select packages and scopes** and pick the `@jet-lang` scope (the package
     doesn't exist yet), and pick a short expiration.
  2. In the repository, under *Settings > Secrets and variables > Actions*,
     add the secret `NPM_TOKEN` with the token, and the variable
     `NPM_PUBLISH` set to `true`.
  3. Merge a release PR: the publish job publishes `@jet-lang/runtime`.
  4. Then on npmjs.com, under the package's *Settings > Trusted Publisher*,
     add GitHub Actions with repository `hansbinderup/jet` and workflow
     `release.yml`, and delete the token and the `NPM_TOKEN` secret. Later
     releases publish without a token, with provenance.
- **PyPI**: PyPI allows trusted publishing before the first upload. On
  pypi.org, under *Your projects > Publishing*, add a pending publisher:
  project `jet-lang-runtime`, owner `hansbinderup`, repository `jet`, workflow
  `release.yml`, no environment. Then set the repository variable
  `PYPI_PUBLISH` to `true`. The next release creates the project and uploads
  the wheel and sdist.
- **NuGet**: nuget.org allows trusted publishing before the first upload too.
  1. On nuget.org, open your user name > **Trusted Publishing** and add a
     policy: repository owner `hansbinderup`, repository `jet`, workflow file
     `release.yml`, no environment. The policy covers every package you own,
     new ones included.
  2. In the repository, add the secret `NUGET_USER` with your nuget.org
     profile name (not your email), and set the variable `NUGET_PUBLISH` to
     `true`.
  3. The next release pushes `JetLang.Runtime` and its symbols. The
     publish job trades GitHub's OIDC token for a NuGet key that lasts an
     hour, so there is no long-lived key to keep. A new policy may only be
     active for 7 days until its first publish; restart it on the same page
     if no release went out in time.
  4. Optional: ask NuGet to reserve the `JetLang.` prefix (see "ID prefix
     reservation" in the NuGet docs) so the package gets a verified badge.
- **crates.io**: like npm, trusted publishing can only be set up for a crate
  that exists, so the first publish needs a token:
  1. On crates.io, open your avatar > **Account Settings** > **API Tokens** >
     **New Token**. Give it the scopes **publish-new** and
     **publish-update**, limit it to the crate `jet-lang-runtime`, and pick a
     short expiration.
  2. In the repository, add the secret `CARGO_REGISTRY_TOKEN` with the token,
     and set the variable `CRATES_PUBLISH` to `true`.
  3. Merge a release PR: the publish job publishes `jet-lang-runtime`.
  4. Then on crates.io, under the crate's *Settings > Trusted Publishing*,
     add GitHub with repository owner `hansbinderup`, repository `jet` and
     workflow `release.yml`, no environment. Delete the token and the
     `CARGO_REGISTRY_TOKEN` secret: later releases log in with
     `rust-lang/crates-io-auth-action` and a token that lasts only for the
     job.

- **Maven Central** (Kotlin, Java and Android): it has no trusted publishing, so it keeps a token.
  1. Sign in to https://central.sonatype.com with GitHub. That verifies the
     namespace `io.github.hansbinderup` by itself.
  2. Open your avatar > **View Account** > **Generate User Token**, and add its
     two halves as the secrets `MAVEN_CENTRAL_USERNAME` and
     `MAVEN_CENTRAL_PASSWORD`.
  3. Central only takes signed files. Make a key with `gpg --gen-key`, send
     the public half to a key server with
     `gpg --keyserver keyserver.ubuntu.com --send-keys <key id>`, and add the
     output of `gpg --armor --export-secret-keys <key id>` as the secret
     `MAVEN_SIGNING_KEY` and its passphrase as `MAVEN_SIGNING_PASSWORD`.
  4. Set the variable `MAVEN_PUBLISH` to `true`. The next release publishes
     `io.github.hansbinderup:jet-lang-runtime` (`scripts/publish-maven.sh`). A
     version on Central can't be changed or deleted.

- **pub.dev** (Dart and Flutter): automated publishing (no token) can only be set
  up for a package that exists, and the first version can't be published from CI.
  1. After merging a release PR, run `git checkout vX.Y.Z`,
     `python3 generator/package.py dart`, and then `dart pub publish` in
     `dist/packages/dart`. It signs in with a Google account, which becomes the
     package's owner.
  2. On pub.dev, under the package's **Admin** tab, enable **Automated
     publishing from GitHub Actions** with repository `hansbinderup/jet` and tag
     pattern `v{{version}}`, and tick **Enable publishing from
     `workflow_dispatch` events**.
  3. Set the repository variable `PUB_PUBLISH` to `true`. From the next release
     on, the publish job starts `.github/workflows/pub.yml` on the new tag. pub.dev
     only accepts runs on a tag, and the release workflow runs on `main`. A
     version on pub.dev can't be changed or deleted, only retracted.

### Adding a language package

Add `packages/<lang>/` with the package files, have `generator/package.py`
copy the generated runtime into it, list its version file under
`extra-files` in `release-please-config.json`, and add a publish step
to the publish job.

## The docs site

The docs and the sandbox are one page, published on GitHub Pages at
https://hansbinderup.github.io/jet/ by `.github/workflows/pages.yml`, which runs
after every Release run. Each release keeps its own copy (`vX.Y.Z/`), `dev/` is
`main`, and the version picker switches between them. The pages come from the
Markdown files listed in `demo/docs.json`; [demo/README.md](demo/README.md)
explains how to add one.
