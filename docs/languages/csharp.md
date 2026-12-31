# Jet for .NET

A single C# file, `Jet.cs`, packaged as
[`JetLang.Runtime`](https://www.nuget.org/packages/JetLang.Runtime) on NuGet. It needs only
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

Only loading and evaluating can fail. The other examples on this page leave the
handling out to stay short.

| Exception | From | Means | What to do |
|---|---|---|---|
| `JetException` | `new JetProgram` | The rule is wrong: bad syntax, an unknown name, a type mismatch | Reject the rule, report the message and keep the version you have |
| `JetRuntimeException` | `Evaluate` | These inputs are wrong: one is missing, a division by zero, a host function threw | Fail this call only. The program is fine for the next one |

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

In code, match on the error's `Code`, not on its message, which can change in any
release. [How Jet runs](../guide/how-jet-runs.md#keep-programs-in-a-cache) has a cache that keeps the old version when a new one
fails to load.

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
`Path`, `Line`, `Column`, `Hint`) plus `Problems`, the full list. [Problem codes](../../SPEC.md#problem-codes)
lists the codes.

## Your own functions

Add them to a `JetFunctions` object and pass it when loading. Each one has a
name, a signature and a function that takes the arguments as a `JsonArray` and
returns a `JsonNode` of the declared result type. Rules call them like methods
(`email.matches('...')`) or like functions (`matches(email, '...')`).

```csharp
using System.Text.RegularExpressions;

var functions = new JetFunctions()   // Add throws JetException, see Errors
    .Add("matches", "string, string -> bool", a => Regex.IsMatch((string)a[0]!, (string)a[1]!))
    .Add("lookup", "string -> json", a => cache.Get((string)a[0]!));

var rules = new JetProgram(rulesJson, functions);
```

| When | What fails | You get |
|---|---|---|
| You register it (`Add`) | A name built into Jet, or a signature it can't read | `JetException`, `invalid_function` |
| A rule loads | A call with the wrong argument types | `JetException` |
| A rule runs | The function threw | `JetRuntimeException` |

> [!NOTE]
> Functions are synchronous. Fetch remote data before you call `Evaluate`, and
> hand it to the rules as a `json` input.

Arguments read like parsed JSON, so `(double)a[0]` works for a `double`
parameter even when the rule passed an int such as `3`.

## Compiling rules for micro-jet

`JetBytecode.ToBytecode` compiles a rule to [micro-jet](bytecode.md) bytecode, so
a server in .NET can send devices rules they load without parsing or
type checking.

> [!NOTE]
> Compiling is optional. The compiler is part of the NuGet package, in a file of its own. If you copy `Jet.cs` by
> hand, add `JetBytecode.cs` only to an app that compiles rules.

```csharp
using Jet;

// For microjet_load_bytecode on the device
byte[] bytes = JetBytecode.ToBytecode(rulesJson);

// With host functions, and for a device built with fewer features
byte[] small = JetBytecode.ToBytecode(rulesJson, functions, JetTarget.Numeric);
```

* **Rule:** pass the JSON text rather than a node, so the bytecode records its hash.
* **Target:** the micro-jet build of your devices. Use a preset (full, the
  default, numeric or minimal) or one with changes, such as `JetTarget.Full with { Strings = false }`.

[Bytecode](bytecode.md) covers the rest: host functions, errors, and loading on the
device.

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

* Inputs with a default (`"bool = false"`) may be left out.
* Strings count Unicode code points, so `'😀'.length()` is 1, not its 2 UTF-16
  units.
* An `int` that overflows 64 bits is an error.
* A `double` can be NaN or infinite (`0.0 / 0.0`), which `ToJsonString()` can't
  write. It can write every other output.
