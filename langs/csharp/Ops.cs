// C# implementations of every Jet operator and method.
//
// Each method tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged method and calls it with the arguments in signature order:
//
//   bool -> bool   int -> long   double -> double (ints are converted first)
//   string -> string   list<T> -> List<object?>   record -> Dictionary<string, object?>
//   json -> object? holding null, bool, long, double, string, List<object?> or
//           Dictionary<string, object?>
//   T (any element) -> object?
//   lazy operand -> a Func returning the value
//   fn<T, R> -> Func<object?, object?> taking one element
//   Work, for overloads that count work themselves ("work": "own")
//
// A list<double> can hold longs (an int list widened to double), so read its
// elements with D(x). Untagged helpers are fine. Everything here is private to
// the runtime: the generator places this file inside `internal static class Ops`.
// jet:ide-only:begin
#nullable enable
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using static Jet.Support;

namespace Jet;

internal static class Ops
{
// jet:ide-only:end

// ---------------------------------------------------------------- helpers

const long MaxExact = (1L << 53) - 1; // ints are exact only up to 2^53 on every runtime (JS numbers are doubles)

/// <summary>ints are 64-bit; anything beyond is an overflow.</summary>
static long Checked(Func<long> f)
{
    try { return f(); }
    catch (OverflowException) { throw new JetRuntimeException(Msg.integer_overflow()); }
}

/// <summary>A number as double: the elements of a list of doubles may still be longs.</summary>
internal static double D(object? x) => x is long l ? l : (double)x!;

static List<object?> L(IEnumerable<object?> xs) => new(xs);

static bool Member(object? x, List<object?> xs)
{
    foreach (var y in xs) if (Equals(x, y)) return true;
    return false;
}

// ---------------------------------------------------------------- logic

// jet:op logical_or
static bool logical_or(bool a, Func<bool> b) => a || b();
// jet:op logical_and
static bool logical_and(bool a, Func<bool> b) => a && b();
// jet:op logical_not
static bool logical_not(bool a) => !a;

// ---------------------------------------------------------------- equality and order

// jet:op eq_bool
static bool eq_bool(bool a, bool b) => a == b;
// jet:op eq_int
static bool eq_int(long a, long b) => a == b;
// jet:op eq_double
static bool eq_double(double a, double b) => a == b;
// jet:op eq_string
static bool eq_string(string a, string b) => a == b;

// jet:op ne_bool
static bool ne_bool(bool a, bool b) => a != b;
// jet:op ne_int
static bool ne_int(long a, long b) => a != b;
// jet:op ne_double
static bool ne_double(double a, double b) => a != b;
// jet:op ne_string
static bool ne_string(string a, string b) => a != b;

// Strings compare by code point (CmpStr), as the spec requires.
// jet:op lt_int
static bool lt_int(long a, long b) => a < b;
// jet:op lt_double
static bool lt_double(double a, double b) => a < b;
// jet:op lt_string
static bool lt_string(string a, string b) => CmpStr(a, b) < 0;

// jet:op le_int
static bool le_int(long a, long b) => a <= b;
// jet:op le_double
static bool le_double(double a, double b) => a <= b;
// jet:op le_string
static bool le_string(string a, string b) => CmpStr(a, b) <= 0;

// jet:op gt_int
static bool gt_int(long a, long b) => a > b;
// jet:op gt_double
static bool gt_double(double a, double b) => a > b;
// jet:op gt_string
static bool gt_string(string a, string b) => CmpStr(a, b) > 0;

// jet:op ge_int
static bool ge_int(long a, long b) => a >= b;
// jet:op ge_double
static bool ge_double(double a, double b) => a >= b;
// jet:op ge_string
static bool ge_string(string a, string b) => CmpStr(a, b) >= 0;

// jet:op in_bool
static bool in_bool(bool x, List<object?> xs) => Member(x, xs);
// jet:op in_int
static bool in_int(long x, List<object?> xs) => Member(x, xs);
// jet:op in_double
static bool in_double(double x, List<object?> xs)
{
    foreach (var y in xs) if (D(y) == x) return true;
    return false;
}
// jet:op in_string
static bool in_string(string x, List<object?> xs) => Member(x, xs);

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
static long add_int(long a, long b) => Checked(() => checked(a + b));
// jet:op add_double
static double add_double(double a, double b) => a + b;
// jet:op concat_string
static string concat_string(string a, string b) => a + b;
// jet:op concat_list
static List<object?> concat_list(List<object?> a, List<object?> b) => L(a.Concat(b));

// jet:op sub_int
static long sub_int(long a, long b) => Checked(() => checked(a - b));
// jet:op sub_double
static double sub_double(double a, double b) => a - b;

// jet:op mul_int
static long mul_int(long a, long b) => Checked(() => checked(a * b));
// jet:op mul_double
static double mul_double(double a, double b) => a * b;

// jet:op div_int
static long div_int(long a, long b)
{
    if (b == 0) Fail(Msg.division_by_zero());
    return Checked(() => checked(a / b));  // C# division truncates toward zero, as Jet's does
}

// jet:op div_double
static double div_double(double a, double b) => a / b;  // IEEE: x / 0 is +-inf, 0 / 0 is nan

// jet:op mod_int
static long mod_int(long a, long b)
{
    if (b == 0) Fail(Msg.modulo_by_zero());
    return b == -1 ? 0 : a % b;  // sign follows a; long.MinValue % -1 would throw
}

// jet:op mod_double
static double mod_double(double a, double b) => a % b;  // fmod: x % 0 and inf % x are nan

// jet:op neg_int
static long neg_int(long a) => Checked(() => checked(-a));
// jet:op neg_double
static double neg_double(double a) => -a;

// ---------------------------------------------------------------- lists

// jet:op index
static object? index(List<object?> xs, long i)
{
    if (i < 0 || i >= xs.Count) Fail(Msg.index_out_of_range(i, xs.Count));
    return xs[(int)i];
}

// jet:op size
static long size(List<object?> xs) => xs.Count;

// jet:op sum_int
static long sum_int(List<object?> xs)
{
    long s = 0;
    foreach (var x in xs) s = add_int(s, (long)x!);
    return s;
}

// jet:op sum_double
static double sum_double(List<object?> xs)
{
    double s = 0;
    foreach (var x in xs) s += D(x);  // plain left-to-right addition, like every other runtime
    return s;
}

// jet:op map
static List<object?> map(List<object?> xs, Func<object?, object?> f) => L(xs.Select(f).ToList());
// jet:op filter
static List<object?> filter(List<object?> xs, Func<object?, object?> f) => L(xs.Where(x => (bool)f(x)!).ToList());

// jet:op all
static bool all(List<object?> xs, Func<object?, object?> f)
{
    foreach (var x in xs) if (!(bool)f(x)!) return false;
    return true;
}

// jet:op any
static bool any(List<object?> xs, Func<object?, object?> f)
{
    foreach (var x in xs) if ((bool)f(x)!) return true;
    return false;
}

// ---------------------------------------------------------------- list helpers

static List<object?> NonEmpty(List<object?> xs, string what)
{
    if (xs.Count == 0) Fail(Msg.empty_list(what));
    return xs;
}

static int CountOk(long n, string what)
{
    if (n < 0) Fail(Msg.negative_count(what, n));
    return (int)Math.Min(n, int.MaxValue);
}

/// <summary>Sort order: numbers ascending with NaN last, strings by code point.</summary>
/// <summary>A stable sort (List.Sort is not stable).</summary>
static List<object?> StableSort(IEnumerable<object?> xs)
{
    var items = xs as List<object?> ?? new List<object?>(xs);
    return SortByKeys(items, items.ToArray());
}

/// <summary>
/// xs in ascending order of keys (one per element, all int, all string, or numbers), stable. Sorts an
/// index array with the keys unboxed into a typed array, ties broken by position, which is much
/// cheaper than LINQ's OrderBy with a comparer on boxed keys.
/// </summary>
static List<object?> SortByKeys(List<object?> xs, object?[] keys)
{
    int n = keys.Length;
    var idx = new int[n];
    for (int i = 0; i < n; i++) idx[i] = i;
    if (Array.TrueForAll(keys, k => k is long))
    {
        var ks = Array.ConvertAll(keys, k => (long)k!);
        Array.Sort(idx, (i, j) => { int c = ks[i].CompareTo(ks[j]); return c != 0 ? c : i.CompareTo(j); });
    }
    else if (Array.TrueForAll(keys, k => k is string))
    {
        var ks = Array.ConvertAll(keys, k => (string)k!);
        Array.Sort(idx, (i, j) => { int c = CmpStr(ks[i], ks[j]); return c != 0 ? c : i.CompareTo(j); });
    }
    else
    {
        var ks = Array.ConvertAll(keys, k => D(k));
        Array.Sort(idx, (i, j) =>
        {
            double p = ks[i], q = ks[j];
            int c = double.IsNaN(p) ? (double.IsNaN(q) ? 0 : 1) : double.IsNaN(q) ? -1 : p.CompareTo(q);  // NaN last
            return c != 0 ? c : i.CompareTo(j);
        });
    }
    var out_ = new List<object?>(n);
    foreach (int i in idx) out_.Add(xs[i]);
    return out_;
}

static List<object?> Unique(IEnumerable<object?> xs)
{
    var out_ = new List<object?>();
    var seen = new HashSet<object?>();
    bool nan = false;
    foreach (var x in xs)
    {
        if (x is double d && double.IsNaN(d))
        {
            if (!nan) { nan = true; out_.Add(x); }
        }
        else if (seen.Add(x)) out_.Add(x);
    }
    return out_;
}

static double ExtremeDouble(List<object?> xs, string what, bool smaller)
{
    double m = D(NonEmpty(xs, what)[0]);
    foreach (var o in xs)
    {
        double x = D(o);
        if (double.IsNaN(m) || double.IsNaN(x)) return double.NaN;
        if (smaller ? x < m : x > m) m = x;
    }
    return m;
}

static long ExtremeInt(List<object?> xs, string what, bool smaller)
{
    long m = (long)NonEmpty(xs, what)[0]!;
    foreach (var o in xs)
    {
        long x = (long)o!;
        if (smaller ? x < m : x > m) m = x;
    }
    return m;
}

// jet:op count
static long count(List<object?> xs, Func<object?, object?> f)
{
    long n = 0;
    foreach (var x in xs) if ((bool)f(x)!) n++;
    return n;
}

// jet:op first
static object? first(List<object?> xs) => NonEmpty(xs, "first()")[0];
// jet:op last
static object? last(List<object?> xs) => NonEmpty(xs, "last()")[xs.Count - 1];
// jet:op reverse
static List<object?> reverse(List<object?> xs) { var r = L(xs); r.Reverse(); return r; }
// jet:op take
static List<object?> take(List<object?> xs, long n) => L(xs.Take(CountOk(n, "take()")).ToList());
// jet:op skip
static List<object?> skip(List<object?> xs, long n) => L(xs.Skip(CountOk(n, "skip()")).ToList());

// jet:op sort_int
static List<object?> sort_int(List<object?> xs) => StableSort(xs);
// jet:op sort_double
static List<object?> sort_double(List<object?> xs) => StableSort(xs.Select(x => (object?)D(x)));
// jet:op sort_string
static List<object?> sort_string(List<object?> xs) => StableSort(xs);

// jet:op sort_by
static List<object?> sort_by(List<object?> xs, Func<object?, object?> f, Work work)
{
    var keys = new object?[xs.Count];
    for (int i = 0; i < keys.Length; i++)
    {
        keys[i] = f(xs[i]);
        if (keys[i] is string key) work.Text(key);
    }
    return SortByKeys(xs, keys);
}

// jet:op distinct_bool
static List<object?> distinct_bool(List<object?> xs) => Unique(xs);
// jet:op distinct_int
static List<object?> distinct_int(List<object?> xs) => Unique(xs);
// jet:op distinct_double
static List<object?> distinct_double(List<object?> xs) => Unique(xs.Select(x => (object?)D(x)));
// jet:op distinct_string
static List<object?> distinct_string(List<object?> xs) => Unique(xs);

// jet:op avg_int
static double avg_int(List<object?> xs) => (double)sum_int(NonEmpty(xs, "avg()")) / xs.Count;
// jet:op avg_double
static double avg_double(List<object?> xs) => sum_double(NonEmpty(xs, "avg()")) / xs.Count;

// jet:op min_list_int
static long min_list_int(List<object?> xs) => ExtremeInt(xs, "min()", true);
// jet:op min_list_double
static double min_list_double(List<object?> xs) => ExtremeDouble(xs, "min()", true);
// jet:op max_list_int
static long max_list_int(List<object?> xs) => ExtremeInt(xs, "max()", false);
// jet:op max_list_double
static double max_list_double(List<object?> xs) => ExtremeDouble(xs, "max()", false);

// jet:op join
static string join(List<object?> xs, string sep, Work work)
{
    work.Spend(xs.Count * Work.Of(sep));
    return string.Join(sep, xs.Select(x => (string)x!));
}

// ---------------------------------------------------------------- strings
// Positions and lengths count Unicode code points, not UTF-16 units.

/// <summary>The code points of s, each as a string.</summary>
static List<string> Chars(string s)
{
    var out_ = new List<string>(s.Length);
    for (int i = 0; i < s.Length; i++)
    {
        if (char.IsHighSurrogate(s[i]) && i + 1 < s.Length && char.IsLowSurrogate(s[i + 1]))
        {
            out_.Add(s.Substring(i, 2));
            i++;
        }
        else out_.Add(s[i].ToString());
    }
    return out_;
}

static bool IsSpace(char c) => c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';

static string MapAscii(string s, char from, char to, int delta)
{
    var sb = new StringBuilder(s.Length);
    foreach (var c in s) sb.Append(c >= from && c <= to ? (char)(c + delta) : c);
    return sb.ToString();
}

// jet:op length
static long length(string s) => CpCount(s, s.Length);
// jet:op upper
static string upper(string s) => MapAscii(s, 'a', 'z', 'A' - 'a');  // ASCII only, like every runtime
// jet:op lower
static string lower(string s) => MapAscii(s, 'A', 'Z', 'a' - 'A');
// jet:op trim
static string trim(string s)
{
    int a = 0, b = s.Length;
    while (a < b && IsSpace(s[a])) a++;
    while (b > a && IsSpace(s[b - 1])) b--;
    return s.Substring(a, b - a);
}
/// <summary>Counts looking for a text in s, on top of reading both.</summary>
static void Search(string s, string part, Work work) => work.Spend(Work.Of(s) * Work.Of(part));

// jet:op contains
static bool contains(string s, string part, Work work)
{
    Search(s, part, work);
    return s.Contains(part, StringComparison.Ordinal);
}
// jet:op starts_with
static bool starts_with(string s, string prefix) => s.StartsWith(prefix, StringComparison.Ordinal);
// jet:op ends_with
static bool ends_with(string s, string suffix) => s.EndsWith(suffix, StringComparison.Ordinal);
// jet:op index_of
static long index_of(string s, string part, Work work)
{
    Search(s, part, work);
    int i = s.IndexOf(part, StringComparison.Ordinal);
    return i < 0 ? -1 : CpCount(s, i);
}

// jet:op substring_from
static string substring_from(string s, long start) => substring(s, start, length(s));

// jet:op substring
static string substring(string s, long start, long end)
{
    var cs = Chars(s);
    if (start < 0 || end > cs.Count || start > end)
        Fail(Msg.substring_range(start, end, cs.Count));
    return string.Concat(cs.Skip((int)start).Take((int)(end - start)));
}

// jet:op replace
static string replace(string s, string from, string to, Work work)
{
    if (from.Length == 0) Fail(Msg.empty_search());
    Search(s, from, work);
    long each = 1 + Work.Of(to);
    for (int i = s.IndexOf(from, StringComparison.Ordinal); i >= 0; i = s.IndexOf(from, i + from.Length, StringComparison.Ordinal)) work.Spend(each);
    return s.Replace(from, to, StringComparison.Ordinal);
}

// jet:op split
static List<object?> split(string s, string sep, Work work)
{
    Search(s, sep, work);
    var parts = sep.Length == 0 ? L(Chars(s)) : L(s.Split(sep, StringSplitOptions.None));
    work.Items(parts);
    return parts;
}

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

const long Day = 86400;
const long MinTime = -62167219200;  // 0000-01-01T00:00:00Z
const long MaxTime = 253402300799;  // 9999-12-31T23:59:59Z

static long FDiv(long a, long b) { long q = a / b; return (a % b != 0 && (a < 0) != (b < 0)) ? q - 1 : q; }
static long FMod(long a, long b) => a - b * FDiv(a, b);
static bool IsLeap(long y) => y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
static long MonthDays(long y, long m) =>
    new long[] { 31, IsLeap(y) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }[m - 1];

static long DaysFromCivil(long y, long m, long d)
{
    y -= m <= 2 ? 1 : 0;
    long era = FDiv(y, 400);
    long yoe = y - era * 400;
    long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static (long Y, long M, long D) CivilFromDays(long z)
{
    z += 719468;
    long era = FDiv(z, 146097);
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    long d = doy - (153 * mp + 2) / 5 + 1;
    long m = mp < 10 ? mp + 3 : mp - 9;
    return (yoe + era * 400 + (m <= 2 ? 1 : 0), m, d);
}

static (long Y, long M, long D) Civil(long t, string what)
{
    if (t < MinTime || t > MaxTime) Fail(Msg.time_range(what, t));
    return CivilFromDays(FDiv(t, Day));
}

static readonly Regex Iso = new(
    @"\A([0-9]{4})-([0-9]{2})-([0-9]{2})(?:[T ]([0-9]{2}):([0-9]{2})(?::([0-9]{2})(?:\.[0-9]+)?)?(Z|[+-][0-9]{2}:[0-9]{2})?)?\z",
    RegexOptions.CultureInvariant);

static string Pad(long n, int w) => n.ToString(CultureInfo.InvariantCulture).PadLeft(w, '0');

// jet:op time_of_string
static long time_of_string(string s)
{
    var m = Iso.Match(s);
    void Bad() => Fail(Msg.invalid_time(s));
    if (!m.Success) Bad();
    long G(int i) => m.Groups[i].Success ? long.Parse(m.Groups[i].Value, CultureInfo.InvariantCulture) : 0;
    long y = G(1), mo = G(2), d = G(3), h = G(4), mi = G(5), sec = G(6);
    if (mo < 1 || mo > 12 || d < 1 || d > MonthDays(y, mo) || h > 23 || mi > 59 || sec > 59) Bad();
    long offset = 0;
    string zone = m.Groups[7].Value;
    if (zone.Length > 0 && zone != "Z")
    {
        long oh = long.Parse(zone.Substring(1, 2), CultureInfo.InvariantCulture);
        long om = long.Parse(zone.Substring(4, 2), CultureInfo.InvariantCulture);
        if (oh > 23 || om > 59) Bad();
        offset = (zone[0] == '-' ? -1 : 1) * (oh * 3600 + om * 60);
    }
    return DaysFromCivil(y, mo, d) * Day + h * 3600 + mi * 60 + sec - offset;
}

// jet:op date_of_time
static string date_of_time(long t)
{
    var (y, m, d) = Civil(t, "date()");
    return $"{Pad(y, 4)}-{Pad(m, 2)}-{Pad(d, 2)}";
}

// jet:op datetime_of_time
static string datetime_of_time(long t)
{
    long s = FMod(t, Day);
    return $"{date_of_time(t)}T{Pad(s / 3600, 2)}:{Pad(s / 60 % 60, 2)}:{Pad(s % 60, 2)}Z";
}

// jet:op year
static long year(long t) => Civil(t, "year()").Y;
// jet:op month
static long month(long t) => Civil(t, "month()").M;
// jet:op day
static long day(long t) => Civil(t, "day()").D;
// jet:op hour
static long hour(long t) => FMod(t, Day) / 3600;
// jet:op minute
static long minute(long t) => FMod(t, 3600) / 60;
// jet:op second
static long second(long t) => FMod(t, 60);
// jet:op weekday
static long weekday(long t) => FMod(FDiv(t, Day) + 3, 7) + 1;  // 1970-01-01 was a Thursday
// jet:op add_days
static long add_days(long t, long n) => add_int(t, mul_int(n, Day));

// jet:op add_months
static long add_months(long t, long n)
{
    var (y, m, d) = Civil(t, "add_months()");
    long total = 0;
    try { total = checked(y * 12 + (m - 1) + n); }
    catch (OverflowException) { Fail(Msg.add_months_range()); }
    long ny = FDiv(total, 12), nm = FMod(total, 12) + 1;
    if (ny < 0 || ny > 9999) Fail(Msg.add_months_range());
    return DaysFromCivil(ny, nm, Math.Min(d, MonthDays(ny, nm))) * Day + FMod(t, Day);
}

// jet:op days_between
static long days_between(long a, long b) => FDiv(b, Day) - FDiv(a, Day);

// ---------------------------------------------------------------- json

static string Kind(object? j) => j switch
{
    null => "null",
    bool => "boolean",
    long or double => "number",
    string => "string",
    List<object?> => "array",
    _ => "object",
};

// jet:op json_at
static object? json_at(object? j, long i)
{
    if (j is null) FailMissing(Msg.json_index_null(i));
    if (j is not List<object?> xs) throw Error(Msg.json_index_type(i, Kind(j)));
    if (i < 0 || i >= xs.Count) FailMissing(Msg.index_out_of_range(i, xs.Count));
    return xs[(int)i];
}

// jet:op json_key
static object? json_key(object? j, string k)
{
    if (j is null) FailMissing(Msg.json_member_null(k));
    if (j is not Dictionary<string, object?> o) throw Error(Msg.json_member_type(k, Kind(j)));
    if (!o.TryGetValue(k, out var v)) FailMissing(Msg.json_no_key(k));
    return v;
}

// jet:op size_json
static long size_json(object? j) => j switch
{
    List<object?> xs => xs.Count,
    Dictionary<string, object?> o => o.Count,
    _ => throw Error(Msg.json_size_type(Kind(j))),
};

// jet:op json_get
static object? json_get(object? j, string k)
{
    if (j is not Dictionary<string, object?> o) throw Error(Msg.json_get_type(k, Kind(j)));
    return o.TryGetValue(k, out var v) ? v : null;
}

// jet:op json_has
static bool json_has(object? j, string k) => j is Dictionary<string, object?> o && o.ContainsKey(k);

// jet:op json_keys
static List<object?> json_keys(object? j, Work work)
{
    if (j is not Dictionary<string, object?> o) throw Error(Msg.json_keys_type(Kind(j)));
    work.Spend(o.Count);
    foreach (var key in o.Keys) work.Text(key);
    var keys = o.Keys.ToList();
    keys.Sort(CmpStr);  // keys are unique, so an unstable sort is fine
    return L(keys);
}

// jet:op json_is_null
static bool json_is_null(object? j) => j is null;

// jet:op json_as_bool
static bool json_as_bool(object? j) => j is bool b ? b : throw Error(Msg.json_conversion("as_bool", Kind(j)));

// jet:op json_as_int
static long json_as_int(object? j)
{
    if (j is long l) return l;
    if (j is double d && WholeInt(d)) return (long)d;  // whole numbers such as 3.0
    throw Error(Msg.json_conversion("as_int", (j is double x ? StringOfNumber(x) : Kind(j))));
}

// jet:op json_as_double
static double json_as_double(object? j) => j is long or double ? D(j) : throw Error(Msg.json_conversion("as_double", Kind(j)));

// jet:op json_as_string
static string json_as_string(object? j, Work work)
{
    if (j is not string s) throw Error(Msg.json_conversion("as_string", Kind(j)));
    work.Text(s);
    return s;
}

// jet:op json_as_list
static List<object?> json_as_list(object? j, Work work)
{
    if (j is not List<object?> xs) throw Error(Msg.json_conversion("as_list", Kind(j)));
    work.Items(xs);
    return xs;
}

// ---------------------------------------------------------------- ?? (fallback)

/// <summary>The left json value, or false if it is null or missing (JetMissing from a json access).</summary>
static bool Present(Func<object?> left, out object? v)
{
    try { v = left(); }
    catch (JetMissing) { v = null; }
    return v is not null;
}

// jet:op coalesce_json
static object? coalesce_json(Func<object?> left, Func<object?> right) => Present(left, out var v) ? v : right();
// jet:op coalesce_bool
static bool coalesce_bool(Func<object?> left, Func<bool> right) => Present(left, out var v) ? json_as_bool(v) : right();
// jet:op coalesce_int
static long coalesce_int(Func<object?> left, Func<long> right) => Present(left, out var v) ? json_as_int(v) : right();
// jet:op coalesce_double
static double coalesce_double(Func<object?> left, Func<double> right) => Present(left, out var v) ? json_as_double(v) : right();
// jet:op coalesce_string
static string coalesce_string(Func<object?> left, Func<string> right, Work work)
{
    if (Present(left, out var v)) return json_as_string(v, work);
    string s = right();
    work.Text(s);
    return s;
}

// ---------------------------------------------------------------- math

/// <summary>A double that must become an int: finite and within the exact int range.</summary>
static long ToInt(double d, string what)
{
    if (!double.IsFinite(d) || Math.Abs(d) > MaxExact) Fail(Msg.int_range(what, StringOfNumber(d)));
    return (long)d;
}

/// <summary>Round half away from zero: round(2.5) = 3, round(-2.5) = -3.</summary>
static double RoundHalfAway(double x) => double.IsFinite(x) ? Math.Round(x, MidpointRounding.AwayFromZero) : x;

static double Min2(double a, double b) => double.IsNaN(a) || double.IsNaN(b) ? double.NaN : b < a ? b : a;
static double Max2(double a, double b) => double.IsNaN(a) || double.IsNaN(b) ? double.NaN : b > a ? b : a;

// jet:op abs_int
static long abs_int(long a) => Checked(() => Math.Abs(a));
// jet:op abs_double
static double abs_double(double a) => Math.Abs(a);

// jet:op min_int
static long min_int(long a, long b) => Math.Min(a, b);
// jet:op min_double
static double min_double(double a, double b) => Min2(a, b);
// jet:op max_int
static long max_int(long a, long b) => Math.Max(a, b);
// jet:op max_double
static double max_double(double a, double b) => Max2(a, b);

// jet:op clamp_int
static long clamp_int(long x, long lo, long hi)
{
    if (lo > hi) Fail(Msg.clamp_range(lo, hi));
    return Math.Min(Math.Max(x, lo), hi);
}

// jet:op clamp_double
static double clamp_double(double x, double lo, double hi)
{
    if (lo > hi) Fail(Msg.clamp_range(StringOfNumber(lo), StringOfNumber(hi)));
    return Min2(Max2(x, lo), hi);
}

// jet:op floor_to_int
static long floor_to_int(double x) => ToInt(Math.Floor(x), "floor");
// jet:op ceil_to_int
static long ceil_to_int(double x) => ToInt(Math.Ceiling(x), "ceil");
// jet:op round_to_int
static long round_to_int(double x) => ToInt(RoundHalfAway(x), "round");

// jet:op round_digits
static double round_digits(double x, long n)
{
    if (n < -15 || n > 15) Fail(Msg.round_places(n));
    double f = Math.Pow(10.0, Math.Abs(n));
    double r = n >= 0 ? RoundHalfAway(x * f) / f : RoundHalfAway(x / f) * f;
    return r == 0 ? 0.0 : r;
}

// jet:op pow_int
static long pow_int(long a, long b)
{
    if (b < 0) Fail(Msg.pow_exponent(b, a));
    long r = 1, b2 = a, e = b;
    while (e > 0)
    {
        if (e % 2 == 1) r = mul_int(r, b2);
        if (e > 1) b2 = mul_int(b2, b2);
        e /= 2;
    }
    return r;
}

// jet:op pow_double
static double pow_double(double a, double b)
{
    // As in JavaScript: a nan exponent, or 1 to an infinite power, is nan (.NET's Math.Pow gives 1).
    if (double.IsNaN(b) || (Math.Abs(a) == 1 && double.IsInfinity(b))) return double.NaN;
    return Math.Pow(a, b);
}

// jet:op sqrt_double
static double sqrt_double(double a)
{
    if (a < 0) Fail(Msg.sqrt_negative(StringOfNumber(a)));
    return Math.Sqrt(a);
}

// ---------------------------------------------------------------- conversions

static readonly Regex IntText = new(@"\A[+-]?[0-9]+\z", RegexOptions.CultureInvariant);
static readonly Regex DoubleText = new(@"\A[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?\z", RegexOptions.CultureInvariant);

// jet:op int_of_int
static long int_of_int(long a) => a;
// jet:op int_of_double
static long int_of_double(double d) => ToInt(Math.Truncate(d), "int");

// jet:op int_of_string
static long int_of_string(string s)
{
    if (!IntText.IsMatch(s)) Fail(Msg.not_an_integer(s));
    if (!long.TryParse(s, NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture, out long v) || v < -MaxExact || v > MaxExact)
        Fail(Msg.integer_text_range(s));
    return v;
}

// jet:op double_of_double
static double double_of_double(double d) => d;

// jet:op double_of_string
static double double_of_string(string s)
{
    if (!DoubleText.IsMatch(s)) Fail(Msg.not_a_number(s));
    double v = double.Parse(s, NumberStyles.Float, CultureInfo.InvariantCulture);
    if (!double.IsFinite(v)) Fail(Msg.number_text_range(s));
    return v;
}

// jet:op string_of_bool
static string string_of_bool(bool b) => b ? "true" : "false";
// jet:op string_of_int
static string string_of_int(long i) => i.ToString(CultureInfo.InvariantCulture);

// jet:op string_of_double
static string string_of_double(double d)
{
    if (!double.IsFinite(d)) Fail(Msg.string_not_finite(StringOfNumber(d)));
    return StringOfNumber(d);
}

// jet:op string_of_string
static string string_of_string(string s) => s;
// jet:ide-only:begin
}
// jet:ide-only:end
