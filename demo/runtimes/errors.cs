using System.Text.Json.Nodes;
using Jet;

// A broken rule fails when it loads, so it can be rejected on upload.
try
{
    new JetProgram(File.ReadAllText("typo.jet.json"));
}
catch (JetException e)
{
    Console.WriteLine($"rejected: {e.Message}");   // rejected: steps.fee, column 4: unknown name 'totl'
}

// A valid rule can still fail on bad input while it runs.
var split = new JetProgram(File.ReadAllText("split.jet.json"));
Console.WriteLine(split.Evaluate(new JsonObject { ["bill"] = 100, ["people"] = 4 }).ToJsonString());   // {"share":25}
try
{
    split.Evaluate(new JsonObject { ["bill"] = 100, ["people"] = 0 });
}
catch (JetRuntimeException e)
{
    Console.WriteLine($"failed: {e.Message}");     // failed: division by zero
}
