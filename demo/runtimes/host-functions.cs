using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Jet;

// The app supplies matches(text, regex). Arguments arrive as a JSON array.
var functions = new Dictionary<string, JetFunction>
{
    ["matches"] = new("string, string -> bool", args => Regex.IsMatch((string)args[0]!, (string)args[1]!)),
};

try
{
    // Signatures are checked when the rule loads, before anything runs.
    var rules = new JetProgram(File.ReadAllText("signup.jet.json"), functions);

    var ok = rules.Evaluate(new JsonObject { ["email"] = " Ada@Example.com ", ["username"] = "ada_l" });
    Console.WriteLine(ok.ToJsonString());    // {"valid":true,"email_ok":true,"username_ok":true}

    var bad = rules.Evaluate(new JsonObject { ["email"] = "ada@example", ["username"] = "Ada L" });
    Console.WriteLine(bad.ToJsonString());   // {"valid":false,"email_ok":false,"username_ok":false}
}
catch (JetException e)
{
    Console.Error.WriteLine($"rule rejected: {e.Message}");
}
catch (JetRuntimeException e)
{
    Console.Error.WriteLine($"evaluation failed: {e.Message}");
}
