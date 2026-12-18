// A tiny app that uses the built NuGet package, run by CI to check it installs and works.
using System;
using System.Text.Json.Nodes;
using Jet;

var rules = new JetProgram($$"""
    {
      "jet": "{{JetProgram.Version}}",
      "inputs": { "total": "double", "is_member": "bool = false" },
      "steps": { "fee": "if is_member || total >= 500 then 0 else 39" },
      "outputs": ["fee"]
    }
    """);
JsonObject output = rules.Evaluate(new JsonObject { ["total"] = 120 });
if ((double)output["fee"]! != 39) throw new Exception($"unexpected {output}");

var problems = JetProgram.Validate($$"""{"jet": "{{JetProgram.Version}}", "steps": {"a": "b + 1"}, "outputs": ["a"]}""");
if (problems.Count == 0 || problems[0].Code != "unknown_name") throw new Exception("expected unknown_name");

try
{
    _ = new JetProgram("{");
    throw new Exception("expected a JetException");
}
catch (JetException)
{
}

Console.WriteLine($"JetLang.Runtime package OK {output.ToJsonString()}");
