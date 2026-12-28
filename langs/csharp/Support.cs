// Shared helpers for the C# runtime. Spliced into Jet.cs by the generator.
// jet:ide-only:begin
#nullable enable
using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Globalization;

namespace Jet;
// jet:ide-only:end

/// <summary>Evaluation failed (invalid input, division by zero, index out of range, ...).</summary>
public class JetRuntimeException : Exception
{
    /// <summary>An evaluation failure with a message.</summary>
    public JetRuntimeException(string message) : base(message) { }
    /// <summary>An evaluation failure caused by another exception (a failing host function).</summary>
    public JetRuntimeException(string message, Exception inner) : base(message, inner) { }
}

/// <summary>Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it.</summary>
internal sealed class JetMissing : JetRuntimeException
{
    public JetMissing(string message) : base(message) { }
}

/// <summary>What an evaluation may still do (SPEC.md, "Work"), and what is counted for each kind of thing.</summary>
internal sealed class Work
{
    const int PerText = @@WORK_TEXT@@;  // characters

    long _left;
    readonly long _limit;
    internal Work(long limit) => _left = _limit = limit;

    internal void Spend(long n)
    {
        _left -= n;
        if (_left < 0) Support.Fail(Msg.too_much_work(_limit));
    }

    /// <summary>What a text counts.</summary>
    internal static long Of(string s) => s.Length < PerText ? 0 : Support.CpCount(s, s.Length) / PerText;

    internal void Text(string s)
    {
        if (s.Length >= PerText) Spend(Of(s));
    }
    internal void Items(List<object?> xs) => Spend(xs.Count);
    internal void Texts(List<object?> xs)
    {
        Items(xs);
        foreach (var x in xs) Text((string)x!);
    }
}

internal static class Support
{
    [DoesNotReturn]
    internal static void Fail(string message) => throw new JetRuntimeException(message);

    [DoesNotReturn]
    internal static void FailMissing(string message) => throw new JetMissing(message);

    internal static JetRuntimeException Error(string message) => new(message);

    /// <summary>The number of code points in the first `units` UTF-16 units of s.</summary>
    internal static int CpCount(string s, int units)
    {
        int n = 0;
        for (int i = 0; i < units; i++, n++)
            if (char.IsHighSurrogate(s[i]) && i + 1 < units && char.IsLowSurrogate(s[i + 1])) i++;
        return n;
    }

    /// <summary>Compare by Unicode code point (not UTF-16 unit), as the spec requires.</summary>
    internal static int CmpStr(string? a, string? b)
    {
        int n = Math.Min(a!.Length, b!.Length);
        for (int i = 0; i < n; i++)
        {
            char x = a[i], y = b[i];
            if (x == y) continue;
            // Surrogates (U+D800-DFFF) encode code points above U+FFFF, so they sort after U+E000-FFFF.
            bool sx = char.IsSurrogate(x), sy = char.IsSurrogate(y);
            if (sx != sy) return sx ? 1 : -1;
            return x - y;
        }
        return a.Length - b.Length;
    }

    /// <summary>A double holding a whole number that fits in a 64-bit int. Not -2^63, which is also what -2^63 - 1 is rounded to.</summary>
    internal static bool WholeInt(double d) =>
        double.IsFinite(d) && Math.Floor(d) == d && d > -9223372036854775808.0 && d < 9223372036854775808.0;

    /// <summary>Shortest text that reads back exactly, formatted like JavaScript (3.0 -> "3", 1e21 -> "1e+21").</summary>
    internal static string StringOfNumber(double d)
    {
        if (double.IsNaN(d)) return "NaN";
        if (double.IsInfinity(d)) return d > 0 ? "Infinity" : "-Infinity";
        if (d == 0) return "0";
        string text = d.ToString("R", CultureInfo.InvariantCulture);  // shortest round-trip, e.g. "1.5E-07"
        string sign = text[0] == '-' ? "-" : "";
        text = text.TrimStart('-');
        int e = text.IndexOfAny(new[] { 'E', 'e' });
        string mantissa = e < 0 ? text : text.Substring(0, e);
        int exp = e < 0 ? 0 : int.Parse(text.Substring(e + 1), NumberStyles.AllowLeadingSign, CultureInfo.InvariantCulture);
        int dot = mantissa.IndexOf('.');
        string whole = dot < 0 ? mantissa : mantissa.Substring(0, dot);
        string frac = dot < 0 ? "" : mantissa.Substring(dot + 1);
        string digits = whole + frac;
        int n = whole.Length + exp;  // value = 0.digits * 10^n
        string stripped = digits.TrimStart('0');
        n -= digits.Length - stripped.Length;
        digits = stripped.TrimEnd('0');
        int k = digits.Length;
        string out_;
        if (k <= n && n <= 21) out_ = digits + new string('0', n - k);
        else if (0 < n && n <= 21) out_ = digits.Substring(0, n) + "." + digits.Substring(n);
        else if (-6 < n && n <= 0) out_ = "0." + new string('0', -n) + digits;
        else
        {
            int x = n - 1;
            out_ = digits.Substring(0, 1) + (k > 1 ? "." + digits.Substring(1) : "") + (x >= 0 ? "e+" : "e-") + Math.Abs(x);
        }
        return sign + out_;
    }
}
