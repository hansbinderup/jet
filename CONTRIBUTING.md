# Working on Jet

Users only ever see the generated single-file runtimes (`jet.hpp`, `jet.js`).
This repository is how they are made:

```
spec/jet.spec.json      what every operator and method means: token, precedence, signatures
langs/<lang>/ops.*      how <lang> implements them: one ordinary, tagged function per overload
langs/<lang>/*.in       the rest of that runtime: parser, type checker, evaluator, JSON in/out
langs/<lang>/pack.json  small glue: how to call an op and convert arguments in <lang>
generator/              turns all of the above into dist/<lang>/...
conformance/cases/      test cases every runtime must pass
```

Setup: Python 3.9+, Node.js 20+, CMake and a C++17 compiler.

```sh
npm run test:js     # generate jet.js and run the conformance suite
npm run test:cpp    # generate jet.hpp (with #line mapping) and run the suite
```

## Add an operator or method

Say you want `xs.max()` for lists of numbers.

**1. Describe it in `spec/jet.spec.json`**, under `methods`:

```json
{ "name": "max", "overloads": [
    { "id": "max_int",    "sig": "list<int> -> int",       "errors": ["empty list"] },
    { "id": "max_double", "sig": "list<double> -> double", "errors": ["empty list"] } ] }
```

The `id` is the name of the function every language must provide. Overloads
are tried in order, and an `int` argument may be promoted to `double`. The
generator works out type checking from the signatures. You don't touch any
type-checking code.

**2. Implement it in every `langs/*/ops.*`**, tagged with the id:

```cpp
// langs/cpp/ops.hpp
// jet:op max_int
inline std::int64_t max_int(const List& xs) {
    if (xs.empty()) fail("max() of an empty list");
    std::int64_t m = xs[0].as_int();
    for (const auto& x : xs) m = std::max(m, x.as_int());
    return m;
}
```

```js
// langs/js/ops.js
// jet:op max_int
function max_int(xs) {
  if (xs.length === 0) fail("max() of an empty list");
  return Math.max(...xs);
}
```

The comment at the top of each `ops` file lists how Jet types arrive as
arguments in that language. These are normal source files, so your IDE
understands them. Anything between `jet:ide-only:begin` and
`jet:ide-only:end` exists only for the IDE and is dropped when generating.

**3. Add conformance cases** in `conformance/cases/`, for example
`max.json` with a few inputs, an empty-list error case, and a
`compile_error` case for `['a'].max()`.

**4. Run `npm run test:js` and `npm run test:cpp`.** If a language is missing
the implementation, the generator stops and names it:

```
error: langs/js/ops.js: no implementation tagged for max_double
```

## Add a language

Copy the JavaScript pack (the smallest) and translate it:

1. **`langs/<lang>/ops.*`**: one tagged function per overload in the spec.
2. **`langs/<lang>/<file>.in`**: the core. It must:
   * tokenize and parse expressions (precedence climbing driven by the
     generated `@@BINARY@@` and `@@UNARY@@` tables)
   * type-check by building a key such as `binary:+(int,double)` and looking it
     up in `@@RESOLVE@@`, then applying the result rule (`$0`, `el$0`,
     `join$0$1`, `list$fn`, or a literal type). See `generator/resolve.py`.
   * order steps by dependency and reject circular references
   * validate inputs, evaluate (the generated `@@EVAL_CASES@@` calls your
     ops), and convert outputs back to JSON
3. **`langs/<lang>/pack.json`**: the template and output names, plus a few
   format strings that tell the generator how to call an op, pass a lazy or
   lambda argument, and extract `bool/int/double/string/list` from a runtime
   value.
4. **A conformance runner** under `conformance/` that loads every case and
   compares outputs (numbers by value). Add it to CI.

The new runtime is done when it passes every conformance case.

## Releasing

Either push a tag like `v0.2.0`, or start it by hand: **Actions > Release >
Run workflow**, pick the branch and enter a version such as `0.2.0` (tick
pre-release if it is one). A manual run tags that branch's latest commit as
`v0.2.0`, and refuses a version that is already tagged.

The release workflow generates the runtimes without line mapping, runs both
suites, and attaches `jet.hpp` and `jet.js` to the GitHub release. The sandbox is
published separately: `.github/workflows/pages.yml` rebuilds it on every
push to `main` and deploys it to https://hansbinderup.github.io/jet/.
