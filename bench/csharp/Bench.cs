// Benchmarks the C# runtime on bench/cases.
//
// Times "load" (new JetProgram from the program text) and "evaluate"
// (Evaluate on a parsed JsonNode) as the median of several rounds, each long
// enough to be steady, after a warm-up so the JIT has settled. Memory is the
// exact bytes allocated by one more run (GC.GetAllocatedBytesForCurrentThread).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using Jet;

static class Bench
{
    static int Main(string[] args)
    {
        string? jsonOut = null;
        var rest = new List<string>();
        for (int i = 0; i < args.Length; i++)
        {
            if (args[i] == "--json" && i + 1 < args.Length) jsonOut = args[++i];
            else rest.Add(args[i]);
        }
        if (rest.Count == 0)
        {
            Console.Error.WriteLine("usage: Bench <cases dir> [--json out.json] [filter]");
            return 2;
        }
        string filter = rest.Count > 1 ? rest[1] : "";

        var results = new JsonArray();
        foreach (var file in Directory.GetFiles(rest[0], "*.json").Where(f => Path.GetFileName(f).Contains(filter)).OrderBy(f => f, StringComparer.Ordinal))
        {
            var c = JsonNode.Parse(File.ReadAllText(file))!.AsObject();
            string name = c["name"]!.GetValue<string>();
            string text = c["program"]!.ToJsonString();
            JsonNode inputs = Scaled(c);
            var program = new JetProgram(text);
            var got = program.Evaluate(inputs);
            if (!Close(got, c["outputs"]))
            {
                Console.Error.WriteLine($"{name}: outputs differ from the case file:\n  got  {got.ToJsonString()}\n  want {c["outputs"]!.ToJsonString()}");
                return 1;
            }

            void Run(string phase, Action f)
            {
                double ns = TimeNs(f);
                long before = GC.GetAllocatedBytesForCurrentThread();
                f();
                long bytes = GC.GetAllocatedBytesForCurrentThread() - before;
                Console.WriteLine($"{name,-18} {phase,-9} {ns / 1e3,12:N1} µs  {bytes / 1024.0,10:N1} KiB");
                results.Add(new JsonObject { ["case"] = name, ["phase"] = phase, ["ns"] = ns, ["bytes"] = bytes });
            }
            Run("load", () => GC.KeepAlive(new JetProgram(text)));
            Run("evaluate", () => GC.KeepAlive(program.Evaluate(inputs)));
        }

        if (jsonOut != null)
        {
            var doc = new JsonObject { ["runtime"] = "csharp", ["dotnet"] = Environment.Version.ToString(), ["results"] = results };
            File.WriteAllText(jsonOut, doc.ToJsonString(new JsonSerializerOptions { WriteIndented = true }) + "\n");
        }
        return 0;
    }

    /// <summary>Median nanoseconds per call over 7 rounds of at least 100 ms each, after 0.5 s of warm-up.</summary>
    static double TimeNs(Action f)
    {
        var warm = Stopwatch.StartNew();
        while (warm.ElapsedMilliseconds < 500) f();
        long n = 1;
        while (true)
        {
            var sw = Stopwatch.StartNew();
            for (long i = 0; i < n; i++) f();
            if (sw.ElapsedMilliseconds >= 100) break;
            n *= 2;
        }
        var rounds = new double[7];
        for (int r = 0; r < rounds.Length; r++)
        {
            var sw = Stopwatch.StartNew();
            for (long i = 0; i < n; i++) f();
            rounds[r] = sw.Elapsed.TotalMilliseconds * 1e6 / n;
        }
        Array.Sort(rounds);
        return rounds[3];
    }

    /// <summary>Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".</summary>
    static JsonNode Scaled(JsonObject c)
    {
        var inputs = c["inputs"]!.DeepClone().AsObject();
        if (c["scale"] is JsonObject scale)
        {
            foreach (var (key, n) in scale)
            {
                var src = inputs[key]!.AsArray();
                var list = new JsonArray();
                for (int i = 0; i < n!.GetValue<int>(); i++)
                {
                    var item = src[i % src.Count]!.DeepClone();
                    if (item is JsonObject o && o["id"] is JsonValue id && id.TryGetValue<long>(out var v))
                        o["id"] = v + i / src.Count * src.Count;
                    list.Add(item);
                }
                inputs[key] = list;
            }
        }
        return inputs;
    }

    /// <summary>Deep equality where numbers compare with a small relative tolerance.</summary>
    static bool Close(JsonNode? a, JsonNode? b)
    {
        if (a is JsonObject oa && b is JsonObject ob)
            return oa.Count == ob.Count && oa.All(kv => ob.ContainsKey(kv.Key) && Close(kv.Value, ob[kv.Key]));
        if (a is JsonArray la && b is JsonArray lb)
            return la.Count == lb.Count && la.Zip(lb).All(p => Close(p.First, p.Second));
        if (a is JsonValue va && b is JsonValue vb && va.GetValueKind() == JsonValueKind.Number && vb.GetValueKind() == JsonValueKind.Number)
        {
            double x = va.GetValue<double>(), y = vb.GetValue<double>();
            return x == y || Math.Abs(x - y) <= 1e-9 * Math.Max(Math.Abs(x), Math.Abs(y));
        }
        return JsonNode.DeepEquals(a, b);
    }
}
