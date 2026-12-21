using Jet;

// Compile on the server or in your build; devices load the file with microjet_load_bytecode.
string rules = File.ReadAllText("shipping.jet.json");
byte[] bytes = JetBytecode.ToBytecode(rules);
File.WriteAllBytes("shipping.jetb", bytes);
Console.WriteLine($"shipping.jetb: {bytes.Length} bytes");   // shipping.jetb: 372 bytes

// Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
try
{
    JetBytecode.ToBytecode(rules, target: JetTarget.Numeric);
}
catch (JetException e)
{
    Console.WriteLine($"{e.Code}: {e.Message}");   // unsupported: the target has no strings ...
}
