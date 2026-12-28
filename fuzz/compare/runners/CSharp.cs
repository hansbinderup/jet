// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the C# runtime.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json.Nodes;
using Jet;

var functions = new Dictionary<string, JetFunction>
{
    ["limit"] = new("double, double, double -> double", a =>
    {
        double x = (double)a[0]!, lo = (double)a[1]!, hi = (double)a[2]!;
        return x < lo ? lo : x > hi ? hi : x;
    }),
    ["count_keys"] = new("json -> int", a => a[0] switch { JsonObject o => o.Count, JsonArray xs => xs.Count, _ => 0 }),
    ["echo"] = new("json -> json", a => a[0]?.DeepClone()),
    ["bad_result"] = new("int -> int", _ => "oops"),
    ["boom"] = new("int -> int", _ => throw new InvalidOperationException("boom")),
};

using var input = new StreamReader(Console.OpenStandardInput(), new UTF8Encoding(false));
using var output = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)) { AutoFlush = true, NewLine = "\n" };
while (input.ReadLine() is string line)
{
    string[] parts = line.Split('\t');
    output.WriteLine(Run(parts[0], parts[1], long.Parse(parts[2])).ToJsonString());
}

JsonObject Run(string program, string inputs, long maxWork)
{
    try
    {
        var problems = JetProgram.Validate(program, functions);
        if (problems.Count > 0) return new JsonObject { ["problems"] = new JsonArray(problems.Select(Show).ToArray()) };
        return new JsonObject { ["outputs"] = Finite(new JetProgram(program, functions, maxWork).Evaluate(inputs)) };
    }
    catch (JetRuntimeException e)
    {
        return new JsonObject { ["error"] = e.Message };
    }
    catch (Exception e)
    {
        return new JsonObject { ["crash"] = e.ToString() };
    }
}

static JsonNode Show(Problem p)
{
    var o = new JsonObject { ["code"] = p.Code, ["message"] = p.Message, ["path"] = p.Path };
    if (p.Line != null) (o["line"], o["column"]) = (p.Line, p.Column);
    if (p.Hint != null) o["hint"] = p.Hint;
    return o;
}

// System.Text.Json can't write NaN and infinity: null, as the other runtimes' JSON text has it.
static JsonNode? Finite(JsonNode? v) => v switch
{
    JsonObject o => new JsonObject(o.Select(p => KeyValuePair.Create(p.Key, Finite(p.Value)))),
    JsonArray xs => new JsonArray(xs.Select(Finite).ToArray()),
    JsonValue n when n.TryGetValue(out double d) && !double.IsFinite(d) => null,
    _ => v?.DeepClone(),
};
