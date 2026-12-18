# JetLang.Runtime

The .NET runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. One
assembly, no dependencies beyond System.Text.Json. .NET 8+.

```sh
dotnet add package JetLang.Runtime
```

```csharp
using System.Text.Json.Nodes;
using Jet;

try
{
    var rules = new JetProgram("""
        {
          "jet": "0.1",
          "inputs": { "total": "double", "is_member": "bool = false" },
          "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
          "outputs": ["fee"]
        }
        """);

    JsonObject outputs = rules.Evaluate(new JsonObject { ["total"] = 120 });
    Console.WriteLine(outputs);  // {"fee":39}
}
catch (JetException e)          // the rule failed to load
{
    Console.Error.WriteLine(e.Message);
}
catch (JetRuntimeException e)   // the inputs failed to evaluate
{
    Console.Error.WriteLine(e.Message);
}
```

- [.NET guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/csharp.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/)

This package is generated from the Jet repository; report issues and send
changes there.
