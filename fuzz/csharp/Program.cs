// SharpFuzz harness for the C# runtime, driven by libFuzzer through libfuzzer-dotnet. Checks the
// contract every runtime shares (fuzz/README.md):
//   1. JetProgram.Validate never throws, whatever the bytes.
//   2. new JetProgram throws only JetException.
//   3. Validate reports no problems exactly when new JetProgram succeeds.
//   4. Evaluate throws only JetRuntimeException.
using System;
using System.Collections.Generic;
using System.Text;
using System.Text.Json.Nodes;
using Jet;
using SharpFuzz;

sealed class FuzzBug : Exception
{
    public FuzzBug(string message, Exception? inner = null) : base(message, inner) { }
}

static class Harness
{
    // The same host functions in every harness, so programs that call them load everywhere.
    static readonly Dictionary<string, JetFunction> Functions = new()
    {
        ["limit"] = new("double, double, double -> double", a => Math.Min(Math.Max((double)a[0]!, (double)a[1]!), (double)a[2]!)),
        ["count_keys"] = new("json -> int", a => a[0] switch { JsonObject o => o.Count, JsonArray xs => xs.Count, _ => 0 }),
        ["bad_result"] = new("int -> int", _ => "oops"),
        ["boom"] = new("int -> int", _ => throw new InvalidOperationException("boom")),
    };

    static void TestOne(ReadOnlySpan<byte> data)
    {
        int nul = data.IndexOf((byte)0);
        string text = Encoding.UTF8.GetString(nul < 0 ? data : data[..nul]);
        string inputs = nul < 0 ? "{}" : Encoding.UTF8.GetString(data[(nul + 1)..]);

        IReadOnlyList<Problem> problems;
        try
        {
            problems = JetProgram.Validate(text, Functions);
        }
        catch (Exception e)
        {
            throw new FuzzBug("Validate threw", e);
        }

        JetProgram program;
        try
        {
            // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
            program = new JetProgram(text, Functions, maxWork: 100_000);
        }
        catch (JetException e)
        {
            if (problems.Count == 0) throw new FuzzBug("new JetProgram failed but Validate found no problems", e);
            return;
        }
        catch (Exception e)
        {
            throw new FuzzBug("new JetProgram threw something other than JetException", e);
        }
        if (problems.Count > 0) throw new FuzzBug($"Validate found problems but new JetProgram succeeded: {problems[0].Message}");

        try
        {
            program.Evaluate(inputs);
        }
        catch (JetRuntimeException)
        {
        }
        catch (Exception e)
        {
            throw new FuzzBug("Evaluate threw something other than JetRuntimeException", e);
        }
    }

    static void Main() => Fuzzer.LibFuzzer.Run(TestOne);
}
