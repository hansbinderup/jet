// Runs the conformance suite against the generated C# runtime.
//
//     dotnet run --project conformance/csharp [-- filter] [--write-bytecode DIR] [--target PRESET]
//
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --target full|numeric|minimal compiles for that micro-jet preset.
// --threads N [--seconds S] runs the cases from N threads at once: see "Threads" in conformance/README.md.
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using System.Threading;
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
int threads = int.Parse(Flag("--threads") ?? "0");
double seconds = double.Parse(Flag("--seconds") ?? "10", System.Globalization.CultureInfo.InvariantCulture);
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

var paths = Directory.GetFiles(Path.Combine(root, "conformance", "cases"), "*.json")
    .Where(p => filter == null || Path.GetFileName(p).Contains(filter)).OrderBy(p => p, StringComparer.Ordinal).ToList();
// work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
if (threads > 0) paths = paths.Where(p => !Path.GetFileName(p).StartsWith("work-limit-")).ToList();
if (threads > 0) return RunThreads() ? 0 : 1;

foreach (var path in paths)
{
    string file = Path.GetFileName(path);
    var suite = ReadSuite(path);
    var functions = SuiteFunctions(suite);
    string source = SuiteSource(suite);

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
    foreach (var (c, asText) in SuiteRuns(suite))
    {
        string? why = CheckCase(program, c, asText) ?? (asText ? null : CheckWork(c, source, functions));
        if (why == null) passed++;
        else failures.Add($"{file} [{(string)c["name"]!}] ({(asText ? "text" : "values")}): {why}");
    }
}

foreach (var f in failures) Console.WriteLine($"FAIL {f}");
Console.WriteLine($"csharp: {passed} passed, {failures.Count} failed");
if (writeDir != null) Console.WriteLine($"bytecode: {compiled} programs compiled to {writeDir}, {notCompiled} not supported by micro-jet");
return failures.Count > 0 ? 1 : 0;

// Every host function a suite's program calls.
Dictionary<string, JetFunction> SuiteFunctions(JsonObject suite)
{
    var functions = (suite["functions"]?.AsArray() ?? new JsonArray())
        .Select(f => (string)f!).ToDictionary(f => f, f => testFunctions[f]);
    foreach (var (name, node) in suite["fixed_functions"]?.AsObject() ?? new JsonObject())
    {
        var f = node!.AsObject();
        string? returns = f["returns"]?.ToJsonString();
        functions[name] = new JetFunction((string)f["sig"]!, _ => returns == null ? null : JsonNode.Parse(returns));
    }
    return functions;
}

// --threads: every thread loads every program and runs every case, on programs that all threads share.
// A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
bool RunThreads()
{
    var programs = new ConcurrentDictionary<string, JetProgram>();
    ConcurrentQueue<string> wrong = new();
    long loads = 0, evaluations = 0;
    bool stop = false;
    using var start = new Barrier(threads);

    void Check(string file, string? why)
    {
        if (why == null) return;
        wrong.Enqueue($"{file}: {why}");
        if (wrong.Count >= 20) Volatile.Write(ref stop, true);
    }

    void Load(string file, JsonObject suite, string source, Dictionary<string, JetFunction> functions)
    {
        var problems = JetProgram.Validate(source, functions);
        Check(file, CheckProblems(suite, problems));
        try { programs[file] = new JetProgram(source, functions); }
        catch (JetException e) { Check(file, CheckError(e, problems)); }
        try { JetBytecode.ToBytecode(source, functions, JetTarget.Full); }
        catch (JetException e) when (problems.Count > 0 || e.Code == "unsupported") { }
        Interlocked.Increment(ref loads);
    }

    // The functions are shared. A JsonNode isn't made for that, so each thread has its own cases.
    var functions = paths.Select(p => SuiteFunctions(ReadSuite(p))).ToList();
    void Work(int i)
    {
        var suites = paths.Select(p => (File: Path.GetFileName(p), Suite: ReadSuite(p))).Select((s, at) =>
            (s.File, s.Suite, Source: SuiteSource(s.Suite), Functions: functions[at], Runs: s.Suite["cases"] == null ? new() : SuiteRuns(s.Suite).ToList())).ToList();
        void Evaluate(int at)
        {
            var s = suites[at];
            if (!programs.TryGetValue(s.File, out var program)) return;
            foreach (var (c, asText) in s.Runs) Check(s.File, CheckCase(program, c, asText));
            Interlocked.Add(ref evaluations, s.Runs.Count);
        }
        start.SignalAndWait();
        // Together and in the same order, so that the first use of everything happens on many threads.
        for (int at = 0; at < suites.Count && !Volatile.Read(ref stop); at++)
        {
            Load(suites[at].File, suites[at].Suite, suites[at].Source, suites[at].Functions);
            Evaluate(at);
        }
        var clock = System.Diagnostics.Stopwatch.StartNew();
        for (int n = i; !Volatile.Read(ref stop) && clock.Elapsed.TotalSeconds < seconds; n++)
        {
            int at = n % suites.Count;
            if (n % 50 == 0) Load(suites[at].File, suites[at].Suite, suites[at].Source, suites[at].Functions);
            Evaluate(at);
        }
    }

    var pool = Enumerable.Range(0, threads).Select(i => new Thread(() =>
    {
        try { Work(i); }
        catch (Exception e) { Check("a thread", $"threw {e}"); }  // any other exception is a runtime bug
    })).ToList();
    foreach (var t in pool) t.Start();
    foreach (var t in pool) t.Join();
    foreach (var f in wrong) Console.WriteLine($"FAIL {f}");
    Console.WriteLine($"csharp: {threads} threads, {loads} loads, {evaluations} evaluations, {wrong.Count} failed");
    return wrong.IsEmpty;
}

static JsonObject ReadSuite(string path) =>
    JsonNode.Parse(File.ReadAllText(path), documentOptions: new JsonDocumentOptions { MaxDepth = 512 })!.AsObject();

// A suite's program as text. "source" is raw text, for invalid JSON.
static string SuiteSource(JsonObject suite) => suite["source"] is JsonNode raw ? (string)raw! : suite["program"]!.ToJsonString();

// Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
static IEnumerable<(JsonNode Case, bool AsText)> SuiteRuns(JsonObject suite) =>
    suite["cases"]!.AsArray().SelectMany(c => c!["inputs_text"] != null ? new[] { (c, true) } : new[] { (c, false), (c, true) });

// Runs one case; returns what is wrong, or null if it gave the expected result.
static string? CheckCase(JetProgram program, JsonNode c, bool asText)
{
    bool wantError = c["error"] is JsonNode err && (bool)err;
    JsonObject output;
    try
    {
        output = asText
            ? program.Evaluate((string?)c["inputs_text"] ?? c["inputs"]!.ToJsonString())
            : program.Evaluate(c["inputs"]!.DeepClone());
    }
    catch (JetRuntimeException e) { return wantError ? null : $"threw JetRuntimeException: {e.Message}"; }
    catch (Exception e) { return $"threw {e.GetType().Name}: {e.Message}"; }  // any other exception is a runtime bug
    if (wantError) return $"expected an error, got {Show(output)}";
    return Same(output, c["outputs"]) ? null : $"expected {Show(c["outputs"])}, got {Show(output)}";
}

// "work" in a case: evaluating passes with that as its limit, and not with one less.
static string? CheckWork(JsonNode c, string source, Dictionary<string, JetFunction> functions)
{
    if (c["work"] == null) return null;
    long work = (long)c["work"]!;
    string? Error(long limit)
    {
        try
        {
            new JetProgram(source, functions, limit).Evaluate(c["inputs"]!.DeepClone());
            return null;
        }
        catch (JetRuntimeException e)
        {
            return e.Message;
        }
    }
    if (Error(work) is string at) return $"with {work} as its limit: {at}";
    if (work == 0) return null;
    string below = Error(work - 1) ?? "passes too";
    return below.Contains($"more work than its limit of {work - 1}") ? null : $"with {work - 1} as its limit: {below}";
}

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
