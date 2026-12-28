# Jet for .NET

A single C# file, `Jet.cs`, packaged as `JetLang.Runtime`. It needs only
System.Text.Json, which ships with .NET. .NET 8+, nullable annotated, trimming
and AOT friendly.

## Install

```sh
dotnet add package JetLang.Runtime
```

```csharp
using System.Text.Json.Nodes;
using Jet;
```

Without NuGet, download
[`Jet.cs`](https://github.com/hansbinderup/jet/releases/latest/download/Jet.cs)
from the latest release and add it to your project.

## Load and evaluate

```csharp
// Load once: parses and type-checks the rules. Takes JSON text or a JsonNode.
var rules = new JetProgram(File.ReadAllText("shipping.jet.json"));   // throws JetException

// Evaluate as often as you like. Inputs are a JsonObject (or JSON text); so are the outputs.
// Throws JetRuntimeException on bad inputs.
JsonObject output = rules.Evaluate(new JsonObject { ["orders"] = new JsonArray(), ["country"] = "DK" });
Console.WriteLine(output.ToJsonString());   // {"fee":39,"total":0}
double fee = (double)output["fee"]!;
```

> [!WARNING]
> `new JetProgram` throws `JetException` if the rule is broken, and `Evaluate` throws
> `JetRuntimeException` if the inputs are bad. [Errors](#errors) shows how to catch both.

`rules.InputNames` and `rules.OutputNames` list what the program expects and
returns. A loaded `JetProgram` never changes, so one instance can evaluate on
many threads at once.

A `JsonNode` can only belong to one parent, so give each inputs object its own
copy of a shared node (`node.DeepClone()`), or pass JSON text instead.

## Errors

Loading and evaluating are the only calls that can fail. The examples on this
page leave the handling out to stay short; in your app, handle both.

| Exception | From | Means | What to do |
|---|---|---|---|
| `JetException` | `new JetProgram` | The rule is wrong: syntax, unknown name, type mismatch, cycle, an unknown function | Reject the rule and keep running the version you have. Report the message: it names the step, line and column. |
| `JetRuntimeException` | `Evaluate` | These inputs are wrong: a missing or mistyped input, division by zero, index out of range, a host function threw | Fail this call only. The program is fine and can evaluate the next inputs. |

```csharp
// Loading: the rule is wrong. Reject it and keep the version you have.
try
{
    rules = new JetProgram(text);
}
catch (JetException e)
{
    Report(e.Message);   // steps.total, column 12: unknown name 'qty'
}

// Evaluating: these inputs are wrong. Fail this call; the program still works.
try
{
    return rules.Evaluate(inputs);
}
catch (JetRuntimeException e)
{
    Report(e.Message);   // division by zero
}
```

Check rules before they reach the app with `validate` (below), so load errors
are rare in production. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) shows a cache that
keeps the old version when a new one fails to load.

## Limiting how much a rule may do

A rule that does too much work, such as deeply nested loops over long lists, fails with a
`JetRuntimeException` instead of blocking your app. The limit is 10,000,000, about 1 per round of a loop and per
list item read. Set another when you load the rule:

```csharp
var rules = new JetProgram(rulesJson, maxWork: 1_000_000);
```

[How Jet runs](../guide/how-jet-runs.md#how-much-a-rule-may-do) says what counts and when to change it.

## Validating rules in an editor

`JetProgram.Validate` checks a program without throwing and returns every
problem, so a rule builder can underline them all at once. It takes the same
`functions` argument as the constructor.

```csharp
IReadOnlyList<Problem> problems = JetProgram.Validate(rulesJson);   // empty when the rules are fine
// Problem { Code = unknown_field, Message = Order has no field 'qnty', Path = steps.total,
//           Line = 1, Column = 29, Hint = did you mean 'qty'? }
```

A `JetException` thrown by the constructor carries the same fields (`Code`,
`Path`, `Line`, `Column`, `Hint`) plus `Problems`, the full list. The codes
are listed in [SPEC.md](../../SPEC.md#validation).

## Your own functions

Pass `functions` when loading. Each `JetFunction` has a signature and a
function that takes the arguments as a `JsonArray` and returns a `JsonNode` of
the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```csharp
using System.Text.RegularExpressions;

var rules = new JetProgram(rulesJson, new Dictionary<string, JetFunction>
{
    ["matches"] = new("string, string -> bool", a => Regex.IsMatch((string)a[0]!, (string)a[1]!)),
    ["lookup"] = new("string -> json", a => cache.Get((string)a[0]!)),
});
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs: that is a load error. A function that
fails during `Evaluate` causes a runtime error. [Errors](#errors) covers both. A function can't replace a built-in.
An exception thrown by a function becomes a `JetRuntimeException`. Functions
are synchronous: fetch remote data before calling `Evaluate` and hand it to
the rules as a `json` input.

Arguments read like parsed JSON, so `(double)a[0]` works for a `double`
parameter even when the rule passed an int such as `3`.

## Compiling rules for micro-jet

`JetBytecode.ToBytecode`, in a file of its own (`JetBytecode.cs`, part of the
NuGet package), compiles a program to [micro-jet](bytecode.md)
bytecode, so a server in .NET can send devices rules they load without parsing
or type checking (format in [SPEC.md](../../SPEC.md#10-bytecode-optional)).
If you copy `Jet.cs` by hand, leave `JetBytecode.cs` out of an app that only
evaluates rules.

```csharp
using Jet;

byte[] bytes = JetBytecode.ToBytecode(rulesJson); // load it on the device with microjet_load_bytecode
```

Pass the JSON text, so the bytecode records its hash. A rule that calls host
functions needs them passed as the devices register them, with the same
signatures: `JetBytecode.ToBytecode(rulesJson, functions)` (they are never
called).

It throws `JetException` like loading for a program with problems, and with
the code `unsupported` for one micro-jet can't run, such as one with a `json`
value. `JetBytecode.ToBytecode(rulesJson, target: JetTarget.Numeric)` compiles
for a micro-jet built with fewer features (a preset, or a `JetTarget` with
`Doubles`, `Strings`, `Lists`, `Dates` and `HostFunctions`), and throws
`unsupported`, naming the feature, for a rule that needs one the device leaves
out. Compile for the micro-jet release your devices run: they refuse bytecode
from another release. The output is the same, byte for byte, as the other
runtimes'.

## Types at the boundary

| Jet | JSON in | .NET out |
|---|---|---|
| `bool` | `true` / `false` | a `JsonValue` holding a `bool` |
| `int` | a whole number (64-bit), such as `3` or `3.0` | a number; read it with `(long)` |
| `double` | any number | a number; read it with `(double)` |
| `string` | a string | a `JsonValue` holding a `string` |
| `list<T>` | an array | `JsonArray` |
| record | an object with the declared fields | `JsonObject` |
| `json` | any JSON value, `null` included | as is |

Inputs with a default (`"bool = false"`) may be left out. Strings count Unicode
code points, as in every Jet runtime, so `'😀'.length()` is 1 although .NET
stores it as two UTF-16 units. Integer overflow beyond 64 bits is an error. A
`double` output that is NaN or infinite (`0.0 / 0.0`) is a `JsonValue` holding
that double, which `ToJsonString()` can't write; the other outputs always can.

## Building from source

The file is generated from this repository; don't edit it by hand. See
[CONTRIBUTING.md](../../CONTRIBUTING.md). To build and test it locally you need
the .NET 8 SDK or newer:

```sh
npm run test:csharp   # generate Jet.cs and run the conformance suite
```

or, without Node.js:

```sh
python3 generator/generate.py csharp && dotnet run --project conformance/csharp
```
