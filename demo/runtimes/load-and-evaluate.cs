using System.Text.Json.Nodes;
using Jet;

// Load once: parses and type-checks the rule. Takes JSON text or a JsonNode.
var rules = new JetProgram(File.ReadAllText("shipping.jet.json"));   // throws JetException: see Handle errors

// Evaluate as often as you like. Each call throws JetRuntimeException on bad inputs.
var basket = JsonNode.Parse("""[{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]""")!;

// A JsonNode belongs to one parent, so each inputs object gets its own copy.
var sweden = rules.Evaluate(new JsonObject { ["orders"] = basket.DeepClone(), ["country"] = "SE" });
Console.WriteLine(sweden.ToJsonString());   // {"fee":39,"total":271}

var member = rules.Evaluate(new JsonObject { ["orders"] = basket.DeepClone(), ["country"] = "US", ["is_member"] = true });
Console.WriteLine(member.ToJsonString());   // {"fee":0,"total":271}
