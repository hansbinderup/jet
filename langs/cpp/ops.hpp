// C++ implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it as ops::<id>(args...) with the arguments in
// signature order, already converted to C++ types:
//
//   bool -> bool          int -> std::int64_t     double -> double
//   string -> const std::string&                  list<T> -> const List&
//   json -> const nlohmann::json&
//   T (type variable) -> const Value&
//   lazy right-hand side -> a callable returning the value
//   fn<T, R> -> a callable taking const Value& and returning Value
//
// The return value is wrapped in a Value. Untagged helpers are fine.
#include <charconv>
#include <cmath>
#include <limits>
#include <algorithm>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
// jet:ide-only:begin
#pragma once
#include "value.hpp"
// jet:ide-only:end

namespace jet::detail::ops {

// ---------------------------------------------------------------- helpers

constexpr std::int64_t INT_MAX64 = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t INT_MIN64 = std::numeric_limits<std::int64_t>::min();

inline std::int64_t checked_add(std::int64_t a, std::int64_t b) {
    if ((b > 0 && a > INT_MAX64 - b) || (b < 0 && a < INT_MIN64 - b)) fail("integer overflow");
    return a + b;
}

inline std::int64_t checked_sub(std::int64_t a, std::int64_t b) {
    if ((b < 0 && a > INT_MAX64 + b) || (b > 0 && a < INT_MIN64 + b)) fail("integer overflow");
    return a - b;
}

template <class Eq>
bool contains(const List& xs, Eq eq) {
    for (const auto& y : xs)
        if (eq(y)) return true;
    return false;
}

// ---------------------------------------------------------------- logic

// jet:op logical_or
template <class Rhs>
bool logical_or(bool a, Rhs b) { return a || b(); }

// jet:op logical_and
template <class Rhs>
bool logical_and(bool a, Rhs b) { return a && b(); }

// jet:op logical_not
inline bool logical_not(bool a) { return !a; }

// ---------------------------------------------------------------- equality and order

// jet:op eq_bool
inline bool eq_bool(bool a, bool b) { return a == b; }
// jet:op eq_int
inline bool eq_int(std::int64_t a, std::int64_t b) { return a == b; }
// jet:op eq_double
inline bool eq_double(double a, double b) { return a == b; }
// jet:op eq_string
inline bool eq_string(const std::string& a, const std::string& b) { return a == b; }

// jet:op ne_bool
inline bool ne_bool(bool a, bool b) { return a != b; }
// jet:op ne_int
inline bool ne_int(std::int64_t a, std::int64_t b) { return a != b; }
// jet:op ne_double
inline bool ne_double(double a, double b) { return a != b; }
// jet:op ne_string
inline bool ne_string(const std::string& a, const std::string& b) { return a != b; }

// std::string compares bytes as unsigned char; for UTF-8 that is code point order.

// jet:op lt_int
inline bool lt_int(std::int64_t a, std::int64_t b) { return a < b; }
// jet:op lt_double
inline bool lt_double(double a, double b) { return a < b; }
// jet:op lt_string
inline bool lt_string(const std::string& a, const std::string& b) { return a.compare(b) < 0; }

// jet:op le_int
inline bool le_int(std::int64_t a, std::int64_t b) { return a <= b; }
// jet:op le_double
inline bool le_double(double a, double b) { return a <= b; }
// jet:op le_string
inline bool le_string(const std::string& a, const std::string& b) { return a.compare(b) <= 0; }

// jet:op gt_int
inline bool gt_int(std::int64_t a, std::int64_t b) { return a > b; }
// jet:op gt_double
inline bool gt_double(double a, double b) { return a > b; }
// jet:op gt_string
inline bool gt_string(const std::string& a, const std::string& b) { return a.compare(b) > 0; }

// jet:op ge_int
inline bool ge_int(std::int64_t a, std::int64_t b) { return a >= b; }
// jet:op ge_double
inline bool ge_double(double a, double b) { return a >= b; }
// jet:op ge_string
inline bool ge_string(const std::string& a, const std::string& b) { return a.compare(b) >= 0; }

// jet:op in_bool
inline bool in_bool(bool x, const List& xs) { return contains(xs, [&](const Value& y) { return y.as_bool() == x; }); }
// jet:op in_int
inline bool in_int(std::int64_t x, const List& xs) { return contains(xs, [&](const Value& y) { return y.as_int() == x; }); }
// jet:op in_double
inline bool in_double(double x, const List& xs) { return contains(xs, [&](const Value& y) { return y.as_double() == x; }); }
// jet:op in_string
inline bool in_string(const std::string& x, const List& xs) { return contains(xs, [&](const Value& y) { return y.as_string() == x; }); }

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
inline std::int64_t add_int(std::int64_t a, std::int64_t b) { return checked_add(a, b); }
// jet:op add_double
inline double add_double(double a, double b) { return a + b; }
// jet:op concat_string
inline std::string concat_string(const std::string& a, const std::string& b) { return a + b; }
// jet:op concat_list
inline List concat_list(const List& a, const List& b) {
    List out = a;
    out.insert(out.end(), b.begin(), b.end());
    return out;
}

// jet:op sub_int
inline std::int64_t sub_int(std::int64_t a, std::int64_t b) { return checked_sub(a, b); }
// jet:op sub_double
inline double sub_double(double a, double b) { return a - b; }

// jet:op mul_int
inline std::int64_t mul_int(std::int64_t a, std::int64_t b) {
    if (a > 0) {
        if (b > 0 ? a > INT_MAX64 / b : b < INT_MIN64 / a) fail("integer overflow");
    } else if (a < 0) {
        if (b > 0 ? a < INT_MIN64 / b : b < INT_MAX64 / a) fail("integer overflow");
    }
    return a * b;
}
// jet:op mul_double
inline double mul_double(double a, double b) { return a * b; }

// jet:op div_int
inline std::int64_t div_int(std::int64_t a, std::int64_t b) {
    if (b == 0) fail("division by zero");
    if (a == INT_MIN64 && b == -1) fail("integer overflow");
    return a / b;  // truncates toward zero
}
// jet:op div_double
inline double div_double(double a, double b) { return a / b; }

// jet:op mod_int
inline std::int64_t mod_int(std::int64_t a, std::int64_t b) {
    if (b == 0) fail("modulo by zero");
    if (b == -1) return 0;
    return a % b;  // sign of a
}
// jet:op mod_double
inline double mod_double(double a, double b) { return std::fmod(a, b); }

// jet:op neg_int
inline std::int64_t neg_int(std::int64_t a) { return checked_sub(0, a); }
// jet:op neg_double
inline double neg_double(double a) { return -a; }

// ---------------------------------------------------------------- lists

// jet:op index
inline Value index(const List& xs, std::int64_t i) {
    if (i < 0 || static_cast<std::uint64_t>(i) >= xs.size())
        fail("index " + std::to_string(i) + " out of range for list of size " + std::to_string(xs.size()));
    return xs[static_cast<std::size_t>(i)];
}

// jet:op size
inline std::int64_t size(const List& xs) { return static_cast<std::int64_t>(xs.size()); }

// jet:op sum_int
inline std::int64_t sum_int(const List& xs) {
    std::int64_t s = 0;
    for (const auto& x : xs) s = checked_add(s, x.as_int());
    return s;
}

// jet:op sum_double
inline double sum_double(const List& xs) {
    double s = 0;
    for (const auto& x : xs) s += x.as_double();
    return s;
}

// jet:op map
template <class F>
List map(const List& xs, F f) {
    List out;
    out.reserve(xs.size());
    for (const auto& x : xs) out.push_back(f(x));
    return out;
}

// jet:op filter
template <class F>
List filter(const List& xs, F f) {
    List out;
    for (const auto& x : xs)
        if (f(x).as_bool()) out.push_back(x);
    return out;
}

// jet:op all
template <class F>
bool all(const List& xs, F f) {
    for (const auto& x : xs)
        if (!f(x).as_bool()) return false;
    return true;
}

// jet:op any
template <class F>
bool any(const List& xs, F f) {
    for (const auto& x : xs)
        if (f(x).as_bool()) return true;
    return false;
}

// ---------------------------------------------------------------- list helpers

inline const List& non_empty(const List& xs, const char* what) {
    if (xs.empty()) fail(std::string(what) + ": empty list");
    return xs;
}

inline std::size_t count_arg(std::int64_t n, const char* what) {
    if (n < 0) fail(std::string(what) + ": negative count " + std::to_string(n));
    return static_cast<std::size_t>(n);
}

/** Ascending order for numbers (NaN last) and strings (by code point, i.e. UTF-8 bytes). */
inline bool ascending(const Value& a, const Value& b) {
    if (a.is_string()) return a.as_string() < b.as_string();
    double x = a.as_double(), y = b.as_double();
    if (std::isnan(x)) return false;
    return std::isnan(y) || x < y;
}

inline List sorted(List xs) {
    std::stable_sort(xs.begin(), xs.end(), ascending);
    return xs;
}

/** Keeps the first of each value. Equal means ==, except that NaN equals NaN. */
template <class Eq>
List unique(const List& xs, Eq eq) {
    List out;
    for (const auto& x : xs)
        if (std::none_of(out.begin(), out.end(), [&](const Value& y) { return eq(x, y); })) out.push_back(x);
    return out;
}

inline bool same_double(const Value& a, const Value& b) {
    double x = a.as_double(), y = b.as_double();
    return x == y || (std::isnan(x) && std::isnan(y));
}

template <class Pick>
double extreme(const List& xs, const char* what, Pick pick) {
    double m = non_empty(xs, what)[0].as_double();
    for (const auto& x : xs) {
        double v = x.as_double();
        m = std::isnan(m) || std::isnan(v) ? std::nan("") : pick(m, v);
    }
    return m;
}

template <class Pick>
std::int64_t extreme_int(const List& xs, const char* what, Pick pick) {
    std::int64_t m = non_empty(xs, what)[0].as_int();
    for (const auto& x : xs) m = pick(m, x.as_int());
    return m;
}

inline double mean(const List& xs) {
    double s = 0;
    for (const auto& x : non_empty(xs, "avg()")) s += x.as_double();
    return s / static_cast<double>(xs.size());
}

// jet:op count
template <class F>
std::int64_t count(const List& xs, F f) {
    std::int64_t n = 0;
    for (const auto& x : xs)
        if (f(x).as_bool()) ++n;
    return n;
}

// jet:op first
inline Value first(const List& xs) { return non_empty(xs, "first()").front(); }
// jet:op last
inline Value last(const List& xs) { return non_empty(xs, "last()").back(); }
// jet:op reverse
inline List reverse(const List& xs) { return List(xs.rbegin(), xs.rend()); }

// jet:op take
inline List take(const List& xs, std::int64_t n) {
    std::size_t k = std::min(count_arg(n, "take()"), xs.size());
    return List(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(k));
}

// jet:op skip
inline List skip(const List& xs, std::int64_t n) {
    std::size_t k = std::min(count_arg(n, "skip()"), xs.size());
    return List(xs.begin() + static_cast<std::ptrdiff_t>(k), xs.end());
}

// jet:op sort_int
inline List sort_int(const List& xs) { return sorted(xs); }
// jet:op sort_double
inline List sort_double(const List& xs) { return sorted(xs); }
// jet:op sort_string
inline List sort_string(const List& xs) { return sorted(xs); }

// jet:op sort_by
template <class F>
List sort_by(const List& xs, F f) {
    std::vector<std::pair<Value, std::size_t>> keyed;
    keyed.reserve(xs.size());
    for (std::size_t i = 0; i < xs.size(); ++i) keyed.emplace_back(f(xs[i]), i);
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return ascending(a.first, b.first); });
    List out;
    out.reserve(xs.size());
    for (const auto& k : keyed) out.push_back(xs[k.second]);
    return out;
}

// jet:op distinct_bool
inline List distinct_bool(const List& xs) {
    return unique(xs, [](const Value& a, const Value& b) { return a.as_bool() == b.as_bool(); });
}
// jet:op distinct_int
inline List distinct_int(const List& xs) {
    return unique(xs, [](const Value& a, const Value& b) { return a.as_int() == b.as_int(); });
}
// jet:op distinct_double
inline List distinct_double(const List& xs) { return unique(xs, same_double); }
// jet:op distinct_string
inline List distinct_string(const List& xs) {
    return unique(xs, [](const Value& a, const Value& b) { return a.as_string() == b.as_string(); });
}

// jet:op avg_int
inline double avg_int(const List& xs) { return mean(xs); }
// jet:op avg_double
inline double avg_double(const List& xs) { return mean(xs); }

// jet:op min_list_int
inline std::int64_t min_list_int(const List& xs) {
    return extreme_int(xs, "min()", [](std::int64_t a, std::int64_t b) { return a < b ? a : b; });
}
// jet:op min_list_double
inline double min_list_double(const List& xs) {
    return extreme(xs, "min()", [](double a, double b) { return a < b ? a : b; });
}
// jet:op max_list_int
inline std::int64_t max_list_int(const List& xs) {
    return extreme_int(xs, "max()", [](std::int64_t a, std::int64_t b) { return a > b ? a : b; });
}
// jet:op max_list_double
inline double max_list_double(const List& xs) {
    return extreme(xs, "max()", [](double a, double b) { return a > b ? a : b; });
}

// jet:op join
inline std::string join(const List& xs, const std::string& sep) {
    std::string out;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        if (i) out += sep;
        out += xs[i].as_string();
    }
    return out;
}

// ---------------------------------------------------------------- strings
// Strings are UTF-8. Positions and lengths count Unicode code points.

inline bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

inline std::int64_t code_points(const std::string& s, std::size_t bytes) {
    std::int64_t n = 0;
    for (std::size_t i = 0; i < bytes; ++i)
        if (!is_continuation(s[i])) ++n;
    return n;
}

/** Byte offset of code point number cp (cp may equal the length: the end). */
inline std::size_t byte_offset(const std::string& s, std::int64_t cp) {
    std::size_t i = 0;
    for (; i < s.size(); ++i)
        if (!is_continuation(s[i]) && cp-- == 0) return i;
    return i;
}

inline bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

// jet:op length
inline std::int64_t length(const std::string& s) { return code_points(s, s.size()); }

// jet:op upper
inline std::string upper(std::string s) {
    for (auto& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}

// jet:op lower
inline std::string lower(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// jet:op trim
inline std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && is_space(s[a])) ++a;
    while (b > a && is_space(s[b - 1])) --b;
    return s.substr(a, b - a);
}

// jet:op contains
inline bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// jet:op starts_with
inline bool starts_with(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

// jet:op ends_with
inline bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// jet:op index_of
inline std::int64_t index_of(const std::string& s, const std::string& part) {
    std::size_t at = s.find(part);
    return at == std::string::npos ? -1 : code_points(s, at);
}

// jet:op substring
inline std::string substring(const std::string& s, std::int64_t start, std::int64_t end) {
    std::int64_t n = length(s);
    if (start < 0 || end > n || start > end)
        fail("substring(" + std::to_string(start) + ", " + std::to_string(end) + ") out of range for a string of length " +
             std::to_string(n));
    std::size_t a = byte_offset(s, start);
    return s.substr(a, byte_offset(s, end) - a);
}

// jet:op substring_from
inline std::string substring_from(const std::string& s, std::int64_t start) { return substring(s, start, length(s)); }

// jet:op replace
inline std::string replace(const std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) fail("replace(): empty search string");
    std::string out;
    std::size_t pos = 0;
    for (std::size_t at; (at = s.find(from, pos)) != std::string::npos; pos = at + from.size()) out.append(s, pos, at - pos).append(to);
    return out.append(s, pos, std::string::npos);
}

// jet:op split
inline List split(const std::string& s, const std::string& sep) {
    List out;
    if (sep.empty()) {
        for (std::size_t i = 0; i < s.size();) {
            std::size_t j = i + 1;
            while (j < s.size() && is_continuation(s[j])) ++j;
            out.push_back(Value(s.substr(i, j - i)));
            i = j;
        }
        return out;
    }
    std::size_t pos = 0;
    for (std::size_t at; (at = s.find(sep, pos)) != std::string::npos; pos = at + sep.size()) out.push_back(Value(s.substr(pos, at - pos)));
    out.push_back(Value(s.substr(pos)));
    return out;
}

// ---------------------------------------------------------------- dates
// Times are Unix seconds (int), always read in UTC. Dates use the proleptic Gregorian
// calendar, years 0000-9999. Conversions follow Howard Hinnant's days_from_civil.

constexpr std::int64_t DAY = 86400;
constexpr std::int64_t MIN_TIME = -62167219200;  // 0000-01-01T00:00:00Z
constexpr std::int64_t MAX_TIME = 253402300799;  // 9999-12-31T23:59:59Z

inline std::int64_t fdiv(std::int64_t a, std::int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }
inline std::int64_t fmod_int(std::int64_t a, std::int64_t b) { return a - b * fdiv(a, b); }
inline bool is_leap(std::int64_t y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
inline std::int64_t month_days(std::int64_t y, std::int64_t m) {
    static const std::int64_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && is_leap(y) ? 29 : days[m - 1];
}

inline std::int64_t days_from_civil(std::int64_t y, std::int64_t m, std::int64_t d) {
    y -= m <= 2 ? 1 : 0;
    const std::int64_t era = fdiv(y, 400), yoe = y - era * 400;
    const std::int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

struct Civil {
    std::int64_t y, m, d;
};

inline Civil civil_from_days(std::int64_t z) {
    z += 719468;
    const std::int64_t era = fdiv(z, 146097), doe = z - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    const std::int64_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
    return {yoe + era * 400 + (m <= 2 ? 1 : 0), m, d};
}

inline Civil civil(std::int64_t t, const char* what) {
    if (t < MIN_TIME || t > MAX_TIME)
        fail(std::string(what) + ": time " + std::to_string(t) + " is outside years 0000-9999");
    return civil_from_days(fdiv(t, DAY));
}

inline std::string pad(std::int64_t n, std::size_t width) {
    std::string s = std::to_string(n);
    return std::string(s.size() < width ? width - s.size() : 0, '0') + s;
}

// jet:op time_of_string
inline std::int64_t time_of_string(const std::string& s) {
    auto bad = [&]() { fail("time('" + s + "'): not an ISO 8601 date such as 2026-12-18 or 2026-12-18T09:30:00Z"); };
    std::size_t i = 0;
    auto digits = [&](std::size_t n) -> std::int64_t {
        std::int64_t v = 0;
        for (std::size_t k = 0; k < n; ++k, ++i) {
            if (i >= s.size() || s[i] < '0' || s[i] > '9') bad();
            v = v * 10 + (s[i] - '0');
        }
        return v;
    };
    auto expect = [&](char c) {
        if (i >= s.size() || s[i] != c) bad();
        ++i;
    };
    const std::int64_t y = digits(4);
    expect('-');
    const std::int64_t mo = digits(2);
    expect('-');
    const std::int64_t d = digits(2);
    std::int64_t h = 0, mi = 0, sec = 0, offset = 0;
    if (i < s.size()) {
        if (s[i] != 'T' && s[i] != ' ') bad();
        ++i;
        h = digits(2);
        expect(':');
        mi = digits(2);
        if (i < s.size() && s[i] == ':') {
            ++i;
            sec = digits(2);
            if (i < s.size() && s[i] == '.') {
                ++i;
                std::size_t start = i;
                while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
                if (i == start) bad();
            }
        }
        if (i < s.size()) {
            if (s[i] == 'Z') {
                ++i;
            } else if (s[i] == '+' || s[i] == '-') {
                const std::int64_t sign = s[i] == '-' ? -1 : 1;
                ++i;
                const std::int64_t oh = digits(2);
                expect(':');
                const std::int64_t om = digits(2);
                if (oh > 23 || om > 59) bad();
                offset = sign * (oh * 3600 + om * 60);
            } else {
                bad();
            }
        }
        if (i != s.size()) bad();
    }
    if (mo < 1 || mo > 12 || d < 1 || d > month_days(y, mo) || h > 23 || mi > 59 || sec > 59) bad();
    return days_from_civil(y, mo, d) * DAY + h * 3600 + mi * 60 + sec - offset;
}

// jet:op date_of_time
inline std::string date_of_time(std::int64_t t) {
    const Civil c = civil(t, "date()");
    return pad(c.y, 4) + "-" + pad(c.m, 2) + "-" + pad(c.d, 2);
}

// jet:op datetime_of_time
inline std::string datetime_of_time(std::int64_t t) {
    const std::int64_t s = fmod_int(t, DAY);
    return date_of_time(t) + "T" + pad(s / 3600, 2) + ":" + pad(s / 60 % 60, 2) + ":" + pad(s % 60, 2) + "Z";
}

// jet:op year
inline std::int64_t year(std::int64_t t) { return civil(t, "year()").y; }
// jet:op month
inline std::int64_t month(std::int64_t t) { return civil(t, "month()").m; }
// jet:op day
inline std::int64_t day(std::int64_t t) { return civil(t, "day()").d; }
// jet:op hour
inline std::int64_t hour(std::int64_t t) { return fmod_int(t, DAY) / 3600; }
// jet:op minute
inline std::int64_t minute(std::int64_t t) { return fmod_int(t, 3600) / 60; }
// jet:op second
inline std::int64_t second(std::int64_t t) { return fmod_int(t, 60); }
// jet:op weekday
inline std::int64_t weekday(std::int64_t t) { return fmod_int(fdiv(t, DAY) + 3, 7) + 1; }  // 1970-01-01 was a Thursday

// jet:op add_days
inline std::int64_t add_days(std::int64_t t, std::int64_t n) { return checked_add(t, mul_int(n, DAY)); }

// jet:op add_months
inline std::int64_t add_months(std::int64_t t, std::int64_t n) {
    const Civil c = civil(t, "add_months()");
    if (n < -120000 || n > 120000) fail("add_months(): result is outside years 0000-9999");
    const std::int64_t total = c.y * 12 + (c.m - 1) + n, ny = fdiv(total, 12), nm = fmod_int(total, 12) + 1;
    if (ny < 0 || ny > 9999) fail("add_months(): result is outside years 0000-9999");
    return days_from_civil(ny, nm, std::min(c.d, month_days(ny, nm))) * DAY + fmod_int(t, DAY);
}

// jet:op days_between
inline std::int64_t days_between(std::int64_t a, std::int64_t b) { return fdiv(b, DAY) - fdiv(a, DAY); }

// ---------------------------------------------------------------- json

inline std::string kind(const json& j) {
    switch (j.type()) {
    case json::value_t::null: return "null";
    case json::value_t::boolean: return "boolean";
    case json::value_t::string: return "string";
    case json::value_t::array: return "array";
    case json::value_t::object: return "object";
    default: return "number";
    }
}

// jet:op json_at
inline Value json_at(const json& j, std::int64_t i) {
    if (j.is_null()) fail_missing("json [" + std::to_string(i) + "]: got null");
    if (!j.is_array()) fail("json [" + std::to_string(i) + "]: expected an array, got " + kind(j));
    if (i < 0 || static_cast<std::uint64_t>(i) >= j.size())
        fail_missing("index " + std::to_string(i) + " out of range for list of size " + std::to_string(j.size()));
    return Value(j[static_cast<std::size_t>(i)]);
}

// jet:op json_key
inline Value json_key(const json& j, const std::string& k) {
    if (j.is_null()) fail_missing("json ." + k + ": got null");
    if (!j.is_object()) fail("json ." + k + ": expected an object, got " + kind(j));
    auto it = j.find(k);
    if (it == j.end()) fail_missing("json has no key '" + k + "'");
    return Value(*it);
}

// jet:op size_json
inline std::int64_t size_json(const json& j) {
    if (!j.is_array() && !j.is_object()) fail("json size(): expected an array or object, got " + kind(j));
    return static_cast<std::int64_t>(j.size());
}

// jet:op json_get
inline Value json_get(const json& j, const std::string& k) {
    if (!j.is_object()) fail("json get('" + k + "'): expected an object, got " + kind(j));
    auto it = j.find(k);
    return Value(it == j.end() ? json(nullptr) : *it);
}

// jet:op json_has
inline bool json_has(const json& j, const std::string& k) { return j.is_object() && j.contains(k); }

// jet:op json_keys
inline List json_keys(const json& j) {
    if (!j.is_object()) fail("json keys(): expected an object, got " + kind(j));
    List out;
    for (const auto& item : j.items()) out.push_back(Value(item.key()));
    return out;
}

// jet:op json_is_null
inline bool json_is_null(const json& j) { return j.is_null(); }

// jet:op json_as_bool
inline bool json_as_bool(const json& j) {
    if (!j.is_boolean()) fail("json as_bool(): got " + kind(j));
    return j.get<bool>();
}

// jet:op json_as_int
inline std::int64_t json_as_int(const json& j) {
    if (j.is_number_integer() && !(j.is_number_unsigned() && j.get<std::uint64_t>() > static_cast<std::uint64_t>(INT_MAX64)))
        return j.get<std::int64_t>();
    if (j.is_number_float()) {
        const double d = j.get<double>();
        if (std::isfinite(d) && std::trunc(d) == d && d >= -9223372036854775808.0 && d < 9223372036854775808.0)
            return static_cast<std::int64_t>(d);
        fail("json as_int(): got " + j.dump());
    }
    fail("json as_int(): got " + kind(j));
}

// jet:op json_as_double
inline double json_as_double(const json& j) {
    if (!j.is_number()) fail("json as_double(): got " + kind(j));
    return j.get<double>();
}

// jet:op json_as_string
inline std::string json_as_string(const json& j) {
    if (!j.is_string()) fail("json as_string(): got " + kind(j));
    return j.get<std::string>();
}

// jet:op json_as_list
inline List json_as_list(const json& j) {
    if (!j.is_array()) fail("json as_list(): got " + kind(j));
    List out;
    out.reserve(j.size());
    for (const auto& x : j) out.push_back(Value(x));
    return out;
}

// ---------------------------------------------------------------- ?? (fallback)

/** The left json value, or nothing if it is null or missing (MissingValue from a json access). */
template <class L>
std::optional<json> present(L left) {
    try {
        json v = left();
        if (!v.is_null()) return v;
    } catch (const MissingValue&) {
    }
    return std::nullopt;
}

// jet:op coalesce_json
template <class L, class R>
json coalesce_json(L left, R right) {
    auto v = present(left);
    return v ? *v : right();
}
// jet:op coalesce_bool
template <class L, class R>
bool coalesce_bool(L left, R right) {
    auto v = present(left);
    return v ? json_as_bool(*v) : right();
}
// jet:op coalesce_int
template <class L, class R>
std::int64_t coalesce_int(L left, R right) {
    auto v = present(left);
    return v ? json_as_int(*v) : right();
}
// jet:op coalesce_double
template <class L, class R>
double coalesce_double(L left, R right) {
    auto v = present(left);
    return v ? json_as_double(*v) : right();
}
// jet:op coalesce_string
template <class L, class R>
std::string coalesce_string(L left, R right) {
    auto v = present(left);
    return v ? json_as_string(*v) : right();
}

// ---------------------------------------------------------------- math

/** Shortest round-trip digits of d, formatted like JavaScript's Number#toString. */
inline std::string number_text(double d) {
    if (std::isnan(d)) return "NaN";
    if (std::isinf(d)) return d < 0 ? "-Infinity" : "Infinity";
    if (d == 0) return "0";
    // Shortest round-trip digits in scientific form, e.g. "1.2345e+02".
    std::string sci;
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    char buf[64];
    auto res = std::to_chars(buf, buf + sizeof buf, d, std::chars_format::scientific);
    sci.assign(buf, res.ptr);
#else
    for (int prec = 1; prec <= 17; ++prec) {
        std::ostringstream os;
        os.imbue(std::locale::classic());
        os.precision(prec - 1);
        os << std::scientific << d;
        double back = 0;
        std::istringstream in(os.str());
        in.imbue(std::locale::classic());
        in >> back;
        if (back == d) { sci = os.str(); break; }
    }
#endif
    std::string out = d < 0 ? "-" : "";
    std::size_t p = d < 0 ? 1 : 0;
    const std::size_t e = sci.find('e');
    std::string digits;
    for (std::size_t i = p; i < e; ++i)
        if (sci[i] != '.') digits += sci[i];
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
    const int k = static_cast<int>(digits.size());
    const int n = std::stoi(sci.substr(e + 1)) + 1;  // value = 0.digits * 10^n
    if (k <= n && n <= 21) {
        out += digits + std::string(static_cast<std::size_t>(n - k), '0');
    } else if (0 < n && n <= 21) {
        out += digits.substr(0, static_cast<std::size_t>(n)) + "." + digits.substr(static_cast<std::size_t>(n));
    } else if (-6 < n && n <= 0) {
        out += "0." + std::string(static_cast<std::size_t>(-n), '0') + digits;
    } else {
        out += digits.substr(0, 1);
        if (k > 1) out += "." + digits.substr(1);
        out += (n - 1 > 0 ? "e+" : "e-") + std::to_string(std::abs(n - 1));
    }
    return out;
}

// Ints in Jet are exact only up to 2^53 on every runtime (JS numbers are doubles), so
// conversions from double reject anything outside that range.
constexpr double MAX_EXACT = 9007199254740991.0;  // 2^53 - 1

inline std::int64_t to_int(double d, const char* what) {
    if (!std::isfinite(d) || d > MAX_EXACT || d < -MAX_EXACT) {
        fail(std::string(what) + ": " + number_text(d) + " is out of range for int");
    }
    return static_cast<std::int64_t>(d);
}

// jet:op abs_int
inline std::int64_t abs_int(std::int64_t a) { return a < 0 ? checked_sub(0, a) : a; }
// jet:op abs_double
inline double abs_double(double a) { return std::fabs(a); }

// jet:op min_int
inline std::int64_t min_int(std::int64_t a, std::int64_t b) { return a < b ? a : b; }
// jet:op min_double
inline double min_double(double a, double b) { return std::isnan(a) || std::isnan(b) ? std::nan("") : (a < b ? a : b); }
// jet:op max_int
inline std::int64_t max_int(std::int64_t a, std::int64_t b) { return a > b ? a : b; }
// jet:op max_double
inline double max_double(double a, double b) { return std::isnan(a) || std::isnan(b) ? std::nan("") : (a > b ? a : b); }

// jet:op clamp_int
inline std::int64_t clamp_int(std::int64_t x, std::int64_t lo, std::int64_t hi) {
    if (lo > hi) fail("clamp: lo (" + std::to_string(lo) + ") is greater than hi (" + std::to_string(hi) + ")");
    return x < lo ? lo : x > hi ? hi : x;
}
// jet:op clamp_double
inline double clamp_double(double x, double lo, double hi) {
    if (lo > hi) fail("clamp: lo (" + number_text(lo) + ") is greater than hi (" + number_text(hi) + ")");
    return max_double(lo, min_double(x, hi));
}

// jet:op floor_to_int
inline std::int64_t floor_to_int(double x) { return to_int(std::floor(x), "floor"); }
// jet:op ceil_to_int
inline std::int64_t ceil_to_int(double x) { return to_int(std::ceil(x), "ceil"); }
// jet:op round_to_int
inline std::int64_t round_to_int(double x) { return to_int(std::round(x), "round"); }  // halves away from zero
// jet:op round_digits
inline double round_digits(double x, std::int64_t n) {
    if (n < -15 || n > 15) fail("round: " + std::to_string(n) + " decimal places is out of range (-15..15)");
    const double f = std::pow(10.0, static_cast<double>(n < 0 ? -n : n));
    const double r = n >= 0 ? std::round(x * f) / f : std::round(x / f) * f;
    return r == 0 ? 0.0 : r;
}

// jet:op pow_int
inline std::int64_t pow_int(std::int64_t a, std::int64_t b) {
    if (b < 0) fail("pow: negative exponent " + std::to_string(b) + " for int; use a double, e.g. pow(" + std::to_string(a) + ".0, " + std::to_string(b) + ")");
    std::int64_t r = 1;
    for (std::int64_t base = a, e = b; e > 0; e /= 2) {
        if (e % 2 == 1) r = mul_int(r, base);
        if (e > 1) base = mul_int(base, base);
    }
    if (r > static_cast<std::int64_t>(MAX_EXACT) || r < -static_cast<std::int64_t>(MAX_EXACT)) fail("integer overflow");
    return r;
}
// jet:op pow_double
inline double pow_double(double a, double b) { return std::pow(a, b); }

// jet:op sqrt_double
inline double sqrt_double(double a) {
    if (a < 0) fail("sqrt of negative number " + number_text(a));
    return std::sqrt(a);
}

// ---------------------------------------------------------------- conversions

// jet:op int_of_int
inline std::int64_t int_of_int(std::int64_t a) { return a; }
// jet:op int_of_double
inline std::int64_t int_of_double(double d) { return to_int(std::trunc(d), "int"); }
// jet:op int_of_string
inline std::int64_t int_of_string(const std::string& s) {
    std::size_t i = (!s.empty() && (s[0] == '+' || s[0] == '-')) ? 1 : 0;
    if (i == s.size()) fail("int: '" + s + "' is not an integer");
    for (std::size_t j = i; j < s.size(); ++j)
        if (s[j] < '0' || s[j] > '9') fail("int: '" + s + "' is not an integer");
    std::int64_t v = 0;
    for (std::size_t j = i; j < s.size(); ++j) {
        v = v * 10 + (s[j] - '0');
        if (v > static_cast<std::int64_t>(MAX_EXACT)) fail("int: '" + s + "' is out of range");
    }
    return s[0] == '-' ? -v : v;
}

// jet:op double_of_double
inline double double_of_double(double d) { return d; }
// jet:op double_of_string
inline double double_of_string(const std::string& s) {
    // [+-]? (digits [. digits?] | . digits) ([eE] [+-]? digits)?
    std::size_t i = 0, n = s.size();
    auto digits = [&] {
        std::size_t start = i;
        while (i < n && s[i] >= '0' && s[i] <= '9') ++i;
        return i > start;
    };
    if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
    bool mantissa = digits();
    if (i < n && s[i] == '.') {
        ++i;
        mantissa = digits() || mantissa;
    }
    bool ok = mantissa;
    if (ok && i < n && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
        ok = digits();
    }
    if (!ok || i != n) fail("double: '" + s + "' is not a number");
    std::istringstream in(s[0] == '+' ? s.substr(1) : s);
    in.imbue(std::locale::classic());  // never a ',' decimal point, whatever the app's locale
    double v = 0;
    in >> v;
    if (!std::isfinite(v) || in.fail()) fail("double: '" + s + "' is out of range");
    return v;
}

// jet:op string_of_bool
inline std::string string_of_bool(bool b) { return b ? "true" : "false"; }
// jet:op string_of_int
inline std::string string_of_int(std::int64_t i) { return std::to_string(i); }

// jet:op string_of_double
inline std::string string_of_double(double d) {
    if (!std::isfinite(d)) fail("string: cannot convert " + number_text(d) + " to string");
    return number_text(d);
}
// jet:op string_of_string
inline std::string string_of_string(const std::string& s) { return s; }

}  // namespace jet::detail::ops
