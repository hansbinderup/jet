# How Jet runs

Jet splits the work in two. **Loading** a rule reads its JSON and type checks
every step. **Evaluating** runs the loaded rule on a set of inputs. Both are
fast: loading takes tens to hundreds of microseconds, evaluating a few. But
loading does more work, so do it once per rule and keep the result, and
evaluate as often as you like.

The rule and the data change at different speeds. The rule, its expressions,
changes rarely: when someone edits it. The inputs change all the time: every
sensor reading, request, order or form field is new data. So the app loads
the rule once and then feeds the same `Program` fresh inputs, again and again.
Each evaluation gives a new result for the new data, and that part takes only
a few microseconds.

![Load once, evaluate many: the server sends a rule, the app loads it once into a Program, then evaluates that Program on every call.](../assets/load-once.svg)

A typical setup looks like this:

1. Your server holds the rules, each with an id and a version.
2. The app downloads them at startup, or when the server says something
   changed, and loads each one into a `Program`.
3. The app keeps the programs in memory and evaluates them on every request,
   event or sensor reading.
4. When a new version arrives, the app loads it and swaps it in. If it fails
   to load, the old version keeps running.

## Load once

Loading parses the JSON, checks every name and type, and resolves every
operator up front. All mistakes in a rule surface here, as a load error with
the step, line and column, so they never show up halfway through an
evaluation.

|  | Load | Evaluate |
|---|---|---|
| **What it does** | Parse, type check, prepare the steps | Run the steps on the inputs |
| **How often** | Once per rule version | Every call |
| **Typical time** | Tens to hundreds of microseconds | A few microseconds for a typical rule |
| **Fails with** | A load error: the rule is wrong | A runtime error: the inputs are wrong, or division by zero |

In the [benchmarks](../../README.md#performance), loading a rule costs about
20 to 200 times as much as evaluating it once, depending on the runtime. So a
rule that is loaded again for every call is still fast, but spends most of its
time loading instead of evaluating.

## Evaluate many times

This is the part that runs all the time, and it is very fast: a few
microseconds for a typical rule. Pass new inputs on every call, such as the
latest sensor reading or the current basket, and get the result for that data.

A loaded `Program` holds no state between calls and never changes. Evaluating
only checks the inputs against their declared types and runs the steps: no
parsing and no type checking of the rule.

The same `Program` can serve any number of calls, so keep it next to the code
that uses it: in a field, a map, or a module variable.

## Keep programs in a cache

Key the cache by rule id, and store the version (or a hash of the JSON) next
to each program, so the app only reloads a rule when it actually changed. Load
the new version before you replace the old one: if it fails, report it and
keep running the version you have.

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

## How much a rule may do

A rule always ends, but nested loops multiply: three over the same 1,000 items are a billion rounds. So
every evaluation counts its work, and a rule that does more than 10,000,000 fails with a runtime error:

```
the rule does more work than its limit of 10000000
```

Work is about 1 per round of a loop, 1 per list item an operator or method reads, and 1 per 10 characters of
text. A sum over 10,000 orders counts 10,000, so rules like the ones in this guide never come near the limit. Every
runtime counts the same, so a rule that passes on the server passes on the device with the same inputs.
[SPEC.md](../../SPEC.md#work) has the exact rules.

You can set another limit when you load a rule. A lower one makes sense when a rule runs for every request, on a
phone, or comes from people you don't trust. At the default a rule can still take seconds, and a few hundred MB
of memory if it builds long lists or text. For rules you don't trust, also limit how long their text may be. The work your own host
functions do isn't counted, only what the rule hands them.

## Check rules before they ship

Every runtime has a `validate` function that returns every problem in a rule
at once, with line, column and a "did you mean" hint. Run it where rules are
written or uploaded, such as an admin page or the server's upload endpoint,
so a broken rule is rejected before any device downloads it. See
[Use cases](use-cases.md#rule-editors-and-admin-pages) for an example.

The app should still handle a load error, because a rule can be valid on the
server and fail on a device. The usual causes are a rule that calls a host
function the app doesn't register, or a rule written for a newer version of
Jet.

## Threads

A loaded program never changes, so one instance can evaluate on many threads
at once in C++, .NET, Rust, Kotlin, Swift and Python. The cache above only needs a lock around the
map, never around `evaluate`. You can load and swap in a new version while
other threads still evaluate the old one. JavaScript and Dart threads share no memory, so those apps
load once per worker or isolate.

Two things are up to your app:

- **Host functions** run on the thread that calls `evaluate`, so several
  threads can be in the same function at once. If it changes something shared,
  such as a cache or a counter, it needs its own lock.
- **Inputs** must not change while an evaluation reads them.

Every change to Jet is tested with dozens of threads that load, swap and
evaluate the same programs. C++, micro-jet, Rust and Swift run that under ThreadSanitizer, a tool that
reports data races.

## Common mistakes

- **Loading inside the request handler.** `new Program(text).evaluate(inputs)`
  on every request pays for the load each time. Load when the rule arrives.
- **Reloading when nothing changed.** Compare the version or a hash before
  you load. Polling the server is fine, loading on every poll is not.
- **Dropping the old program first.** Load the new version, then swap. If
  the new one fails, the app still has a working rule.
- **Ignoring load errors on the device.** Report them back with the rule id
  and version, so the person who wrote the rule finds out.
