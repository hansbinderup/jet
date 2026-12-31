# How Jet runs

Jet splits the work in two: **load** a rule once, then **evaluate** it on every
new set of inputs. The rule changes when someone edits it. The inputs change all
the time.

![Load once, evaluate many: the server sends a rule, the app loads it once into a Program, then evaluates that Program on every call.](../assets/load-once.svg)

|  | Load | Evaluate |
|---|---|---|
| **What it does** | Parse, type check, prepare the steps | Check the inputs, run the steps |
| **How often** | Once per rule version | Every request, event or reading |
| **Typical time** | Tens to hundreds of microseconds | A few microseconds |
| **Fails with** | A load error: the rule is wrong | A runtime error: the inputs are wrong |

A mistake in a rule always shows up when it loads, with the step, line and
column, never halfway through an evaluation. [Performance](performance.md) has
the times for each runtime.

## Keep programs in a cache

Your server holds the rules, each with an id and a version. The app then:

1. downloads the rules at startup, or when the server says one changed;
2. loads a rule only if its version is new;
3. swaps it in once it has loaded. If it fails, the old version keeps running.

In pseudo code (each language guide under **Runtimes** has the exact names
for its runtime):

```pseudo
rules = {}                                   // id -> { version, program }

// When the server sends a rule: load it once.
function update(id, version, text)
  if rules[id] exists and rules[id].version == version
    return                                   // nothing changed, keep the loaded program
  try
    program = Program(text)                  // parse and type check
    rules[id] = { version, program }         // swap only after it loaded
  catch load error e
    report(id, version, e)                   // the old version keeps running

// On every call: no parsing, no type checking.
function run(id, inputs)
  return rules[id].program.evaluate(inputs)  // throws a runtime error on bad inputs
```

> [!WARNING]
> `evaluate` throws a runtime error when the inputs are wrong, such as a
> missing input or a division by zero. The program is still fine for the next
> call. The Errors section of each language guide shows how to catch it.

## Check rules before they ship

Every runtime has a `validate` function that returns every problem in a rule
at once, with line, column and a "did you mean" hint. Run it where rules are
written or uploaded, such as an admin page or the server's upload endpoint,
so a broken rule is rejected before any device downloads it. See
[Use cases](use-cases.md#rule-editors-and-admin-pages) for an example.

The app still needs to handle a load error. A rule that is valid on the server
can fail in an app that doesn't register a host function it calls, or that runs
an older version of Jet.

## Threads

A loaded program never changes, so you never need a lock around `evaluate`.

| Runtime | Threads |
|---|---|
| C++, .NET, Rust, Kotlin, Swift, Python | One `Program` serves many threads at once. You can load and swap in a new version while others still evaluate the old one. The cache above only needs a lock around the map. |
| JavaScript, Dart | Threads share no memory, so load the rule once per worker or isolate. |

Two things are up to your app:

- **Host functions** run on the thread that calls `evaluate`, so several
  threads can be in the same function at once. If it changes something shared,
  such as a cache or a counter, it needs its own lock.
- **Inputs** must not change while an evaluation reads them.

CI tests this with dozens of threads, and runs the native runtimes under
ThreadSanitizer, which reports data races.

## Common mistakes

| Mistake | Do this instead |
|---|---|
| Loading in the request handler: `new Program(text).evaluate(inputs)` | Load when the rule arrives, and keep the program |
| Reloading on every poll | Compare the version or a hash first |
| Dropping the old program before the new one has loaded | Load, then swap |
| Hiding load errors on the device | Report them with the rule id and version, so the author finds out |
