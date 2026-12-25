// Runs the conformance suite against the generated C# runtime.
//
//     dotnet run --project conformance/csharp [-- filter] [--write-bytecode DIR] [--target PRESET]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Jet;

const string FetchUrl = "https://api.example/items";
const string FetchResponse =
    """{"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]}, {"name": "bread", "price": 2, "tags": []}], "count": 2, "next": null}}""";

// Test host functions; see conformance/README.md.
var testFunctions = new Dictionary<string, JetFunction>
{
    ["matches"] = new("string, string -> bool", a => Regex.IsMatch((string)a[0]!, (string)a[1]!, RegexOptions.ECMAScript)),
    ["limit"] = new("double, double, double -> double",
        a => Math.Min(Math.Max((double)a[0]!, (double)a[1]!), (double)a[2]!)),
    ["total_qty"] = new("list<Item> -> int", a => a[0]!.AsArray().Sum(i => (long)i!["qty"]!)),
    ["point"] = new("int, int -> Point", a => new JsonObject { ["x"] = (long)a[0]!, ["y"] = (long)a[1]! }),
    ["bad_result"] = new("int -> int", a => "oops"),
    ["boom"] = new("int -> int", a => throw new InvalidOperationException("boom")),
    ["fetch"] = new("string -> json",
        a => (string)a[0]! == FetchUrl ? JsonNode.Parse(FetchResponse) : new JsonObject { ["error"] = "not found" }),
    ["count_keys"] = new("json -> int", a => a[0] switch
    {
        JsonObject o => o.Count,
        JsonArray xs => xs.Count,
        _ => throw new InvalidOperationException("not a container"),
    }),
};

var argv = args.ToList();
string? Flag(string name)
{
    int i = argv.IndexOf(name);
    if (i < 0 || i + 1 >= argv.Count) return null;
    string value = argv[i + 1];
    argv.RemoveRange(i, 2);
    return value;
}
string? writeDir = Flag("--write-bytecode");
JetTarget target = (Flag("--target") ?? "full") switch
{
    "full" => JetTarget.Full,
    "numeric" => JetTarget.Numeric,
    "minimal" => JetTarget.Minimal,
    var other => throw new ArgumentException($"--target: expected full, numeric or minimal, got {other}"),
};
if (writeDir != null) Directory.CreateDirectory(writeDir);
int compiled = 0, notCompiled = 0;
string root = FindRoot();
string? filter = argv.Count > 0 ? argv[0] : null;
int passed = 0;
var failures = new List<string>();

foreach (var path in Directory.GetFiles(Path.Combine(root, "conformance", "cases"), "*.json").OrderBy(p => p, StringComparer.Ordinal))
{
    string file = Path.GetFileName(path);
    if (filter != null && !file.Contains(filter)) continue;
    var suite = JsonNode.Parse(File.ReadAllText(path), documentOptions: new JsonDocumentOptions { MaxDepth = 512 })!.AsObject();
    var functions = (suite["functions"]?.AsArray() ?? new JsonArray())
        .Select(f => (string)f!).ToDictionary(f => f, f => testFunctions[f]);
    foreach (var (name, f) in suite["fixed_functions"]?.AsObject() ?? new JsonObject())
        functions[name] = new JetFunction((string)f!["sig"]!, _ => f["returns"]?.DeepClone());
    // "source": raw text, for invalid JSON
    string source = suite["source"] is JsonNode raw ? (string)raw! : suite["program"]!.ToJsonString();

    foreach (var f in suite["bad_functions"]?.AsArray() ?? new JsonArray())
    {
        string name = (string)f!["name"]!, want = $"function '{name}': {f["error"]}";
        try
        {
            _ = new JetProgram(source, new Dictionary<string, JetFunction> { [name] = new((string)f["sig"]!, _ => null) });
            failures.Add($"{file}: {want}: loaded");
        }
        catch (JetException e)
        {
            if (e.Code == "invalid_function" && e.Message.Contains(want)) passed++;
            else failures.Add($"{file}: expected invalid_function, {want}, got {e.Code}, {e.Message}");
        }
    }

    // Validate() must agree with loading: no problems for a good program, the listed ones otherwise.
    var problems = JetProgram.Validate(source, functions);
    string? vproblem = CheckProblems(suite, problems);
    if (suite["program"] is JsonNode node) vproblem ??= CheckProblems(suite, JetProgram.Validate(node, functions));
    if (vproblem != null)
    {
        failures.Add($"{file}: validate: {vproblem}");
        continue;
    }

    // Load from text and, unless the case is about the text, from the parsed program.
    JetProgram program;
    try
    {
        program = new JetProgram(source, functions);
        if (suite["program"] is JsonNode parsed) program = new JetProgram(parsed, functions);
    }
    catch (JetException e)
    {
        string? why = CheckError(e, problems);
        if (why == null) passed++;
        else failures.Add($"{file}: load: {why}");
        continue;
    }
    if (problems.Count > 0)
    {
        failures.Add($"{file}: expected a load error, {problems[0].Message}");
        continue;
    }
    string? names = CheckNames(program, suite["program"]!.AsObject());
    if (names != null) failures.Add($"{file}: {names}");
    if ((string)suite["program"]!["jet"]! != JetProgram.Version) failures.Add($"{file}: Version is {JetProgram.Version}");
    if (writeDir != null)
    {
        // The program's text with nothing escaped that needn't be, as the other runtimes' runners write it.
        string text = suite["program"]!.ToJsonString(new JsonSerializerOptions { Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping });
        try
        {
            File.WriteAllBytes(Path.Combine(writeDir, Path.ChangeExtension(file, ".jetb")), JetBytecode.ToBytecode(text, functions, target));
            compiled++;
        }
        catch (JetException e)
        {
            if (e.Code == "unsupported") notCompiled++;
            else failures.Add($"{file}: ToBytecode: {e.Code}: {e.Message}");
        }
    }
    // Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
    var runs = suite["cases"]!.AsArray().SelectMany(c => c!["inputs_text"] != null ? new[] { (c, true) } : new[] { (c, false), (c, true) });
    foreach (var (c, asText) in runs)
    {
        string where = $"{file} [{(string)c["name"]!}] ({(asText ? "text" : "values")})";
        bool wantError = c["error"] is JsonNode err && (bool)err;
        JsonObject output;
        try
        {
            output = asText
                ? program.Evaluate((string?)c["inputs_text"] ?? c["inputs"]!.ToJsonString())
                : program.Evaluate(c["inputs"]!.DeepClone());
        }
        catch (JetRuntimeException e)
        {
            if (wantError) passed++;
            else failures.Add($"{where}: threw JetRuntimeException: {e.Message}");
            continue;
        }
        catch (Exception e)  // any other exception is a runtime bug
        {
            failures.Add($"{where}: threw {e.GetType().Name}: {e.Message}");
            continue;
        }
        if (wantError) failures.Add($"{where}: expected an error, got {Show(output)}");
        else if (!Same(output, c["outputs"])) failures.Add($"{where}: expected {Show(c["outputs"])}, got {Show(output)}");
        else passed++;
    }
}

foreach (var f in failures) Console.WriteLine($"FAIL {f}");
Console.WriteLine($"csharp: {passed} passed, {failures.Count} failed");
if (writeDir != null) Console.WriteLine($"bytecode: {compiled} programs compiled to {writeDir}, {notCompiled} not supported by micro-jet");
return failures.Count > 0 ? 1 : 0;

static string FindRoot()
{
    var dir = new DirectoryInfo(AppContext.BaseDirectory);
    while (dir != null && !Directory.Exists(Path.Combine(dir.FullName, "conformance", "cases"))) dir = dir.Parent;
    return dir?.FullName ?? throw new InvalidOperationException("cannot find the repository root");
}

static string Show(JsonNode? v)
{
    try { return v?.ToJsonString() ?? "null"; }
    catch (ArgumentException) { return "(not finite)"; }
}

// Deep equality where numbers compare by value (3 == 3.0).
static bool Same(JsonNode? a, JsonNode? b)
{
    if (a is null || b is null) return a is null && b is null;
    if (a is JsonArray xa || b is JsonArray) return a is JsonArray x && b is JsonArray y && x.Count == y.Count && x.Zip(y).All(p => Same(p.First, p.Second));
    if (a is JsonObject || b is JsonObject)
    {
        if (a is not JsonObject oa || b is not JsonObject ob || oa.Count != ob.Count) return false;
        return oa.All(p => ob.ContainsKey(p.Key) && Same(p.Value, ob[p.Key]));
    }
    var ka = a.GetValueKind();
    var kb = b.GetValueKind();
    if (ka != kb) return false;
    if (ka == JsonValueKind.Number) return Num(a) == Num(b);
    return a.ToJsonString() == b.ToJsonString();
}

static double Num(JsonNode n) => double.Parse(n.ToJsonString(), System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture);

static string? CheckProblems(JsonObject suite, IReadOnlyList<Problem> problems)
{
    string show = JsonSerializer.Serialize(problems.Select(p => new { code = p.Code, message = p.Message, path = p.Path, line = p.Line, column = p.Column, hint = p.Hint }));
    if (suite["problems"] is JsonArray want)
    {
        if (problems.Count != want.Count) return $"expected {want.Count} problems, got {show}";
        for (int i = 0; i < want.Count; i++)
        {
            var w = want[i]!.AsObject();
            var got = problems[i];
            if (Str(w["code"]) != got.Code) return $"problem {i}: expected code {w["code"]?.ToJsonString()}, got {show}";
            if (Str(w["path"]) != got.Path) return $"problem {i}: expected path {w["path"]?.ToJsonString()}, got {show}";
            if (Int(w["line"]) != got.Line) return $"problem {i}: expected line {w["line"]?.ToJsonString()}, got {show}";
            if (Int(w["column"]) != got.Column) return $"problem {i}: expected column {w["column"]?.ToJsonString()}, got {show}";
            if (Str(w["hint"]) != got.Hint) return $"problem {i}: expected hint {w["hint"]?.ToJsonString()}, got {show}";
            if (w["message"] is JsonNode m && !got.Message.Contains((string)m!)) return $"problem {i}: expected message containing '{(string)m!}', got {show}";
        }
        return null;
    }
    if (suite["compile_error"] is JsonNode ce)
    {
        string text = (string)ce!;
        bool hit = problems.Any(p => $"{p.Path}: {p.Message}".Contains(text) || p.Message.Contains(text));
        return hit ? null : $"expected a problem containing '{text}', got {show}";
    }
    return problems.Count > 0 ? $"expected no problems, got {show}" : null;
}

// A JetException must carry the same problems as Validate(), and be the first of them.
static string? CheckError(JetException e, IReadOnlyList<Problem> problems)
{
    if (problems.Count == 0) return $"JetException: {e.Message}";
    var want = problems[0];
    if ((e.Code, e.Path, e.Line, e.Column, e.Hint) != (want.Code, want.Path, want.Line, want.Column, want.Hint) || !e.Message.EndsWith(want.Message))
        return $"expected the first problem, {want}, got {e.Code}: {e.Message}";
    return e.Problems.Select(p => (p.Path, p.Code)).SequenceEqual(problems.Select(p => ((string?)p.Path, p.Code)))
        ? null
        : $"expected the problems {string.Join(", ", problems)}, got {string.Join(", ", e.Problems.Select(p => p.Message))}";
}

// The names a program gives must be the ones it declares, in order.
static string? CheckNames(JetProgram program, JsonObject rules)
{
    var inputs = (rules["inputs"]?.AsObject() ?? new JsonObject()).Select(p => p.Key);
    var outputs = rules["outputs"]!.AsArray().Select(o => (string)o!);
    return program.InputNames.SequenceEqual(inputs) && program.OutputNames.SequenceEqual(outputs)
        ? null
        : $"expected the names {string.Join(", ", inputs)} and {string.Join(", ", outputs)}, got {string.Join(", ", program.InputNames)} and {string.Join(", ", program.OutputNames)}";
}

static string? Str(JsonNode? n) => n is null ? null : (string)n!;
static int? Int(JsonNode? n) => n is null ? null : (int)n;
