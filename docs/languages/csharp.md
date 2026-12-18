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
JetProgram rules;
try
{
    rules = new JetProgram(File.ReadAllText("shipping.jet.json"));
}
catch (JetException e)
{
    Report($"rule rejected: {e.Message}");
    return;
}

// Evaluate as often as you like. Inputs are a JsonObject (or JSON text); so are the outputs.
try
{
    JsonObject output = rules.Evaluate(new JsonObject { ["orders"] = new JsonArray(), ["country"] = "DK" });
    Console.WriteLine(output.ToJsonString());   // {"fee":39,"total":0}
    double fee = (double)output["fee"]!;
}
catch (JetRuntimeException e)
{
    Report($"evaluation failed: {e.Message}");
}
```

`rules.InputNames` and `rules.OutputNames` list what the program expects and
returns. A loaded `JetProgram` never changes, so one instance can evaluate on
many threads at once.

A `JsonNode` can only belong to one parent, so give each inputs object its own
copy of a shared node (`node.DeepClone()`), or pass JSON text instead.

## Errors

| Exception | When | Example message |
|---|---|---|
| `JetException` | Loading: syntax, unknown name, type mismatch, cycle | `steps.total, column 12: unknown name 'qty'` |
| `JetRuntimeException` | Evaluating: bad input, division by zero, index out of range, a host function threw | `division by zero` |

```csharp
try
{
    new JetProgram(uploaded);
}
catch (JetException e)
{
    RejectUpload(e.Message);
}
```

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

var functions = new Dictionary<string, JetFunction>
{
    ["matches"] = new("string, string -> bool", a => Regex.IsMatch((string)a[0]!, (string)a[1]!)),
    ["lookup"] = new("string -> json", a => cache.Get((string)a[0]!)),
};

try
{
    var rules = new JetProgram(rulesJson, functions);
}
catch (JetException e)
{
    Report(e.Message);   // e.g. a call with the wrong argument types
}
```

Signatures are checked when the rules load, so a call with the wrong argument
types is rejected before anything runs. A function can't replace a built-in.
An exception thrown by a function becomes a `JetRuntimeException`. Functions
are synchronous: fetch remote data before calling `Evaluate` and hand it to
the rules as a `json` input.

Arguments read like parsed JSON, so `(double)a[0]` works for a `double`
parameter even when the rule passed an int such as `3`.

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
