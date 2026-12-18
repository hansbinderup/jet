using System.Text.Json.Nodes;
using Jet;

// Load once: parses and type-checks the rule. Takes JSON text or a JsonNode.
// A broken rule throws a JetException here.
JetProgram rules;
try
{
    rules = new JetProgram(File.ReadAllText("shipping.jet.json"));
}
catch (JetException e)
{
    Console.Error.WriteLine($"rule rejected: {e.Message}");
    return 1;
}

// Evaluate as often as you like. Bad inputs throw a JetRuntimeException.
JsonObject? Shipping(JsonObject inputs)
{
    try
    {
        return rules.Evaluate(inputs);
    }
    catch (JetRuntimeException e)
    {
        Console.Error.WriteLine($"evaluation failed: {e.Message}");
        return null;
    }
}

var basket = JsonNode.Parse("""[{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]""")!;

// A JsonNode belongs to one parent, so each inputs object gets its own copy.
Console.WriteLine(Shipping(new JsonObject { ["orders"] = basket.DeepClone(), ["country"] = "SE" })?.ToJsonString());   // {"fee":39,"total":271}
Console.WriteLine(Shipping(new JsonObject { ["orders"] = basket.DeepClone(), ["country"] = "US", ["is_member"] = true })?.ToJsonString());   // {"fee":0,"total":271}
return 0;
