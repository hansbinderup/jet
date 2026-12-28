// C++ implementations of every Jet operator and method.
//
// Each function tagged `// jet:op <id>` implements the overload with that id
// in spec/jet.spec.json. The generator checks that every overload has exactly
// one tagged function and calls it as ops::<id>(args...) with the arguments in
// signature order, already converted to C++ types:
//
//   bool -> bool          int -> std::int64_t     double -> double
//   string -> const std::string&                  list<T> -> const Items&
//   json -> const Value&, holding a Json: as_json()
//   T (type variable) -> const Value&
//   lazy right-hand side -> a callable returning the value
//   fn<T, R> -> a callable taking const Value& and returning Value
//   Work&, for overloads that count work themselves ("work": "own")
//
// The return value is wrapped in a Value. Untagged helpers are fine.
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
// jet:ide-only:begin
#pragma once
#include "work.hpp"
// jet:ide-only:end

namespace jet::detail::ops {

// ---------------------------------------------------------------- helpers

constexpr std::int64_t INT_MAX64 = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t INT_MIN64 = std::numeric_limits<std::int64_t>::min();

inline std::int64_t checked_add(std::int64_t a, std::int64_t b) {
    if ((b > 0 && a > INT_MAX64 - b) || (b < 0 && a < INT_MIN64 - b)) fail(msg::integer_overflow());
    return a + b;
}

inline std::int64_t checked_sub(std::int64_t a, std::int64_t b) {
    if ((b < 0 && a > INT_MAX64 + b) || (b > 0 && a < INT_MIN64 + b)) fail(msg::integer_overflow());
    return a - b;
}

/** Calls f with every element. Operators that visit a list once in order use this, so that they can also
 *  take the elements of a map or filter as they are made (see Stream), without a list of them. */
template <class F>
void each(const Items& xs, F f) {
    for (const auto& x : xs) f(x);
}

template <class Eq>
bool contains(const Items& xs, Eq eq) {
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
inline bool in_bool(bool x, const Items& xs) { return contains(xs, [&](const Value& y) { return y.as_bool() == x; }); }
// jet:op in_int
inline bool in_int(std::int64_t x, const Items& xs) { return contains(xs, [&](const Value& y) { return y.as_int() == x; }); }
// jet:op in_double
inline bool in_double(double x, const Items& xs) { return contains(xs, [&](const Value& y) { return y.as_double() == x; }); }
// jet:op in_string
inline bool in_string(const std::string& x, const Items& xs) { return contains(xs, [&](const Value& y) { return y.as_string() == x; }); }

// ---------------------------------------------------------------- arithmetic

// jet:op add_int
inline std::int64_t add_int(std::int64_t a, std::int64_t b) { return checked_add(a, b); }
// jet:op add_double
inline double add_double(double a, double b) { return a + b; }
// jet:op concat_string
inline std::string concat_string(const std::string& a, const std::string& b) { return a + b; }
// jet:op concat_list
inline List concat_list(const Items& a, const Items& b) {
    List out;
    out.reserve(a.size() + b.size());
    out.insert(out.end(), a.begin(), a.end());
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
        if (b > 0 ? a > INT_MAX64 / b : b < INT_MIN64 / a) fail(msg::integer_overflow());
    } else if (a < 0) {
        if (b > 0 ? a < INT_MIN64 / b : b < INT_MAX64 / a) fail(msg::integer_overflow());
    }
    return a * b;
}
// jet:op mul_double
inline double mul_double(double a, double b) { return a * b; }

// jet:op div_int
inline std::int64_t div_int(std::int64_t a, std::int64_t b) {
    if (b == 0) fail(msg::division_by_zero());
    if (a == INT_MIN64 && b == -1) fail(msg::integer_overflow());
    return a / b;  // truncates toward zero
}
// jet:op div_double
inline double div_double(double a, double b) { return a / b; }

// jet:op mod_int
inline std::int64_t mod_int(std::int64_t a, std::int64_t b) {
    if (b == 0) fail(msg::modulo_by_zero());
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
inline Value index(const Items& xs, std::int64_t i) {
    if (i < 0 || static_cast<std::uint64_t>(i) >= xs.size())
        fail(msg::index_out_of_range(i, static_cast<std::int64_t>(xs.size())));
    return xs[static_cast<std::size_t>(i)];
}

// jet:op size
inline std::int64_t size(const Items& xs) { return static_cast<std::int64_t>(xs.size()); }
template <class Xs>
std::int64_t size(const Xs& xs) {
    std::int64_t n = 0;
    each(xs, [&](const Value&) { ++n; });
    return n;
}

// jet:op sum_int
template <class Xs>
std::int64_t sum_int(const Xs& xs) {
    std::int64_t s = 0;
    each(xs, [&](const Value& x) { s = checked_add(s, x.as_int()); });
    return s;
}

// jet:op sum_double
template <class Xs>
double sum_double(const Xs& xs) {
    double s = 0;
    each(xs, [&](const Value& x) { s += x.as_double(); });
    return s;
}

// jet:op map
template <class F>
List map(const Items& xs, F f) {
    List out;
    out.reserve(xs.size());
    for (const auto& x : xs) out.push_back(f(x));
    return out;
}

// jet:op filter
template <class F>
List filter(const Items& xs, F f) {
    List out;
    for (const auto& x : xs)
        if (f(x).as_bool()) out.push_back(x);
    return out;
}

// jet:op all
template <class F>
bool all(const Items& xs, F f) {
    for (const auto& x : xs)
        if (!f(x).as_bool()) return false;
    return true;
}

// jet:op any
template <class F>
bool any(const Items& xs, F f) {
    for (const auto& x : xs)
        if (f(x).as_bool()) return true;
    return false;
}

// ---------------------------------------------------------------- list helpers

inline const Items& non_empty(const Items& xs, const char* what) {
    if (xs.empty()) fail(msg::empty_list(what));
    return xs;
}

inline std::size_t count_arg(std::int64_t n, const char* what) {
    if (n < 0) fail(msg::negative_count(what, n));
    return static_cast<std::size_t>(n);
}

inline bool ascending_int(const Value& a, const Value& b) { return a.as_int() < b.as_int(); }

/** Ascending order for numbers as doubles (NaN last) and strings (by code point, i.e. UTF-8 bytes). */
inline bool ascending(const Value& a, const Value& b) {
    if (a.is_string()) return a.as_string() < b.as_string();
    double x = a.as_double(), y = b.as_double();
    if (std::isnan(x)) return false;
    return std::isnan(y) || x < y;
}

inline List sorted(const Items& xs, bool (*before)(const Value&, const Value&) = ascending) {
    List out(xs.begin(), xs.end());
    std::stable_sort(out.begin(), out.end(), before);
    return out;
}

/** Keeps the first of each value, by what key(x) gives. */
template <class Key>
List unique(const Items& xs, Key key) {
    List out;
    std::unordered_set<decltype(key(xs[0]))> seen;
    for (const auto& x : xs)
        if (seen.insert(key(x)).second) out.push_back(x);
    return out;
}

template <class Xs, class Pick>
double extreme(const Xs& xs, const char* what, Pick pick) {
    double m = 0;
    bool any = false;
    each(xs, [&](const Value& x) {
        const double v = x.as_double();
        m = !any ? v : std::isnan(m) || std::isnan(v) ? std::nan("") : pick(m, v);
        any = true;
    });
    if (!any) fail(msg::empty_list(what));
    return m;
}

template <class Xs, class Pick>
std::int64_t extreme_int(const Xs& xs, const char* what, Pick pick) {
    std::int64_t m = 0;
    bool any = false;
    each(xs, [&](const Value& x) {
        m = any ? pick(m, x.as_int()) : x.as_int();
        any = true;
    });
    if (!any) fail(msg::empty_list(what));
    return m;
}

/** The mean of the elements, with add(sum, x) as the sum that x is added to. */
template <class T, class Xs, class Add>
double mean(const Xs& xs, Add add) {
    T s = 0;
    std::size_t n = 0;
    each(xs, [&](const Value& x) {
        s = add(s, x);
        ++n;
    });
    if (n == 0) fail(msg::empty_list("avg()"));
    return static_cast<double>(s) / static_cast<double>(n);
}

/** The texts that add(x, out) appends for each element, with sep in between. */
template <class Xs, class Add>
std::string join_each(const Xs& xs, const std::string& sep, Add add) {
    std::string out;
    bool first = true;
    each(xs, [&](const Value& x) {
        if (!first) out += sep;
        first = false;
        add(x, out);
    });
    return out;
}

// jet:op count
template <class Xs, class F>
std::int64_t count(const Xs& xs, F f) {
    std::int64_t n = 0;
    each(xs, [&](const Value& x) {
        if (f(x).as_bool()) ++n;
    });
    return n;
}

// jet:op first
inline Value first(const Items& xs) { return non_empty(xs, "first()").front(); }
// jet:op last
inline Value last(const Items& xs) { return non_empty(xs, "last()").back(); }
// jet:op reverse
inline List reverse(const Items& xs) { return List(std::make_reverse_iterator(xs.end()), std::make_reverse_iterator(xs.begin())); }

// jet:op take
inline List take(const Items& xs, std::int64_t n) {
    std::size_t k = std::min(count_arg(n, "take()"), xs.size());
    return List(xs.begin(), xs.begin() + static_cast<std::ptrdiff_t>(k));
}

// jet:op skip
inline List skip(const Items& xs, std::int64_t n) {
    std::size_t k = std::min(count_arg(n, "skip()"), xs.size());
    return List(xs.begin() + static_cast<std::ptrdiff_t>(k), xs.end());
}

// jet:op sort_int
inline List sort_int(const Items& xs) { return sorted(xs, ascending_int); }
// jet:op sort_double
inline List sort_double(const Items& xs) { return sorted(xs); }
// jet:op sort_string
inline List sort_string(const Items& xs) { return sorted(xs); }

// jet:op sort_by
template <class F>
List sort_by(const Items& xs, F f, Work& work) {
    std::vector<std::pair<Value, std::size_t>> keyed;
    keyed.reserve(xs.size());
    for (std::size_t i = 0; i < xs.size(); ++i) {
        keyed.emplace_back(f(xs[i]), i);
        if (keyed.back().first.is_string()) work.text(keyed.back().first.as_string());
    }
    // Ints past 2^53 can be equal as doubles, which is how they compare when there are doubles among the keys.
    const bool ints = std::all_of(keyed.begin(), keyed.end(), [](const auto& k) { return k.first.is_int(); });
    const auto before = ints ? ascending_int : ascending;
    std::stable_sort(keyed.begin(), keyed.end(), [&](const auto& a, const auto& b) { return before(a.first, b.first); });
    List out;
    out.reserve(xs.size());
    for (const auto& k : keyed) out.push_back(xs[k.second]);
    return out;
}

// jet:op distinct_bool
inline List distinct_bool(const Items& xs) {
    return unique(xs, [](const Value& x) { return x.as_bool(); });
}
// jet:op distinct_int
inline List distinct_int(const Items& xs) {
    return unique(xs, [](const Value& x) { return x.as_int(); });
}
// jet:op distinct_double
inline List distinct_double(const Items& xs) {
    bool nan = false;  // NaN isn't equal to itself, but only one is kept
    List out;
    std::unordered_set<double> seen;
    for (const auto& x : xs) {
        const double d = x.as_double();
        if (std::isnan(d) ? !std::exchange(nan, true) : seen.insert(d).second) out.push_back(x);
    }
    return out;
}
// jet:op distinct_string
inline List distinct_string(const Items& xs) {
    return unique(xs, [](const Value& x) { return std::string_view(x.as_string()); });
}

// jet:op avg_int
template <class Xs>
double avg_int(const Xs& xs) {
    return mean<std::int64_t>(xs, [](std::int64_t s, const Value& x) { return checked_add(s, x.as_int()); });
}
// jet:op avg_double
template <class Xs>
double avg_double(const Xs& xs) {
    return mean<double>(xs, [](double s, const Value& x) { return s + x.as_double(); });
}

// jet:op min_list_int
template <class Xs>
std::int64_t min_list_int(const Xs& xs) {
    return extreme_int(xs, "min()", [](std::int64_t a, std::int64_t b) { return a < b ? a : b; });
}
// jet:op min_list_double
template <class Xs>
double min_list_double(const Xs& xs) {
    return extreme(xs, "min()", [](double a, double b) { return a < b ? a : b; });
}
// jet:op max_list_int
template <class Xs>
std::int64_t max_list_int(const Xs& xs) {
    return extreme_int(xs, "max()", [](std::int64_t a, std::int64_t b) { return a > b ? a : b; });
}
// jet:op max_list_double
template <class Xs>
double max_list_double(const Xs& xs) {
    return extreme(xs, "max()", [](double a, double b) { return a > b ? a : b; });
}

// jet:op join
inline std::string join(const Items& xs, const std::string& sep, Work& work) {
    work.spend(static_cast<std::int64_t>(xs.size()) * Work::of(sep));
    return join_each(xs, sep, [](const Value& x, std::string& out) { out += x.as_string(); });
}

// ---------------------------------------------------------------- strings
// Strings are UTF-8. Positions and lengths count Unicode code points.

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

/** Upper case for s from position `from` on; ASCII letters only. */
inline void make_upper(std::string& s, std::size_t from = 0) {
    for (std::size_t i = from; i < s.size(); ++i)
        if (s[i] >= 'a' && s[i] <= 'z') s[i] = static_cast<char>(s[i] - 'a' + 'A');
}

inline void make_lower(std::string& s, std::size_t from = 0) {
    for (std::size_t i = from; i < s.size(); ++i)
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a');
}

// jet:op upper
inline std::string upper(std::string s) {
    make_upper(s);
    return s;
}

// jet:op lower
inline std::string lower(std::string s) {
    make_lower(s);
    return s;
}

// jet:op trim
inline std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && is_space(s[a])) ++a;
    while (b > a && is_space(s[b - 1])) --b;
    return s.substr(a, b - a);
}

/** Counts looking for a text in s, on top of reading both. */
inline void search(const std::string& s, const std::string& part, Work& work) { work.spend(Work::of(s) * Work::of(part)); }

// jet:op contains
inline bool contains(const std::string& s, const std::string& part, Work& work) {
    search(s, part, work);
    return s.find(part) != std::string::npos;
}

// jet:op starts_with
inline bool starts_with(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

// jet:op ends_with
inline bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// jet:op index_of
inline std::int64_t index_of(const std::string& s, const std::string& part, Work& work) {
    search(s, part, work);
    std::size_t at = s.find(part);
    return at == std::string::npos ? -1 : code_points(s, at);
}

// jet:op substring
inline std::string substring(const std::string& s, std::int64_t start, std::int64_t end) {
    std::int64_t n = length(s);
    if (start < 0 || end > n || start > end)
        fail(msg::substring_range(start, end, n));
    std::size_t a = byte_offset(s, start);
    return s.substr(a, byte_offset(s, end) - a);
}

// jet:op substring_from
inline std::string substring_from(const std::string& s, std::int64_t start) { return substring(s, start, length(s)); }

// jet:op replace
inline std::string replace(const std::string& s, const std::string& from, const std::string& to, Work& work) {
    if (from.empty()) fail(msg::empty_search());
    search(s, from, work);
    const std::int64_t each = 1 + Work::of(to);
    std::string out;
    std::size_t pos = 0;
    for (std::size_t at; (at = s.find(from, pos)) != std::string::npos; pos = at + from.size()) {
        work.spend(each);
        out.append(s, pos, at - pos).append(to);
    }
    return out.append(s, pos, std::string::npos);
}

// jet:op split
inline List split(const std::string& s, const std::string& sep, Work& work) {
    search(s, sep, work);
    List out;
    if (sep.empty()) {
        work.spend(length(s));
        for (std::size_t i = 0; i < s.size();) {
            std::size_t j = i + 1;
            while (j < s.size() && is_continuation(s[j])) ++j;
            out.push_back(Value(s.substr(i, j - i)));
            i = j;
        }
        return out;
    }
    std::size_t pos = 0;
    work.spend(1);
    for (std::size_t at; (at = s.find(sep, pos)) != std::string::npos; pos = at + sep.size()) {
        work.spend(1);
        out.push_back(Value(s.substr(pos, at - pos)));
    }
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
        fail(msg::time_range(what, t));
    return civil_from_days(fdiv(t, DAY));
}

inline std::string pad(std::int64_t n, std::size_t width) {
    std::string s = std::to_string(n);
    return std::string(s.size() < width ? width - s.size() : 0, '0') + s;
}

// jet:op time_of_string
inline std::int64_t time_of_string(const std::string& s) {
    auto bad = [&]() { fail(msg::invalid_time(s)); };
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
    if (n < -120000 || n > 120000) fail(msg::add_months_range());
    const std::int64_t total = c.y * 12 + (c.m - 1) + n, ny = fdiv(total, 12), nm = fmod_int(total, 12) + 1;
    if (ny < 0 || ny > 9999) fail(msg::add_months_range());
    return days_from_civil(ny, nm, std::min(c.d, month_days(ny, nm))) * DAY + fmod_int(t, DAY);
}

// jet:op days_between
inline std::int64_t days_between(std::int64_t a, std::int64_t b) { return fdiv(b, DAY) - fdiv(a, DAY); }

// ---------------------------------------------------------------- json

// jet:op json_at
inline Value json_at(const Value& v, std::int64_t i) {
    const Json& j = v.as_json();
    if (j.is_null()) fail_missing(msg::json_index_null(i));
    if (!j.is_array()) fail(msg::json_index_type(i, j.type_name()));
    if (i < 0 || static_cast<std::uint64_t>(i) >= j.size())
        fail_missing(msg::index_out_of_range(i, static_cast<std::int64_t>(j.size())));
    return v.part(j[i]);
}

// jet:op json_key
inline Value json_key(const Value& v, const std::string& k) {
    const Json& j = v.as_json();
    if (j.is_null()) fail_missing(msg::json_member_null(k));
    if (!j.is_object()) fail(msg::json_member_type(k, j.type_name()));
    const Json* x = j.find(k);
    if (!x) fail_missing(msg::json_no_key(k));
    return v.part(*x);
}

// jet:op size_json
inline std::int64_t size_json(const Value& v) {
    const Json& j = v.as_json();
    if (!j.is_array() && !j.is_object()) fail(msg::json_size_type(j.type_name()));
    return static_cast<std::int64_t>(j.size());
}

// jet:op json_get
inline Value json_get(const Value& v, const std::string& k) {
    static const Json null;
    const Json& j = v.as_json();
    if (!j.is_object()) fail(msg::json_get_type(k, j.type_name()));
    const Json* x = j.find(k);
    return x ? v.part(*x) : Value::borrow(null);
}

// jet:op json_has
inline bool json_has(const Value& v, const std::string& k) { return v.as_json().contains(k); }

// jet:op json_keys
inline List json_keys(const Value& v, Work& work) {
    const Json& j = v.as_json();
    if (!j.is_object()) fail(msg::json_keys_type(j.type_name()));
    work.spend(static_cast<std::int64_t>(j.size()));
    List out;
    out.reserve(j.size());
    for (const JsonMember& m : j.items()) {
        work.text(m.key);
        out.push_back(Value(m.key));
    }
    std::sort(out.begin(), out.end(), ascending);
    return out;
}

// jet:op json_is_null
inline bool json_is_null(const Value& v) { return v.as_json().is_null(); }

// jet:op json_as_bool
inline bool json_as_bool(const Value& v) {
    const Json& j = v.as_json();
    if (!j.is_bool()) fail(msg::json_conversion("as_bool", j.type_name()));
    return j.get<bool>();
}

// jet:op json_as_int
inline std::int64_t json_as_int(const Value& v) {
    const Json& j = v.as_json();
    if (!j.is_number()) fail(msg::json_conversion("as_int", j.type_name()));
    if (j.is_double() && !Json::whole(j.get<double>())) fail(msg::json_conversion("as_int", number_text(j.get<double>())));
    return j.get<std::int64_t>();
}

// jet:op json_as_double
inline double json_as_double(const Value& v) {
    const Json& j = v.as_json();
    if (!j.is_number()) fail(msg::json_conversion("as_double", j.type_name()));
    return j.get<double>();
}

// jet:op json_as_string
inline std::string json_as_string(const Value& v, Work& work) {
    const Json& j = v.as_json();
    if (!j.is_string()) fail(msg::json_conversion("as_string", j.type_name()));
    work.text(j.string());
    return j.string();
}

// jet:op json_as_list
inline List json_as_list(const Value& v, Work& work) {
    const Json& j = v.as_json();
    if (!j.is_array()) fail(msg::json_conversion("as_list", j.type_name()));
    work.spend(static_cast<std::int64_t>(j.size()));
    List out;
    out.reserve(j.size());
    for (const Json& x : j) out.push_back(v.part(x));
    return out;
}

// ---------------------------------------------------------------- ?? (fallback)

/** The left json value, or nothing if it is null or missing (MissingValue from a json access). */
template <class L>
std::optional<Value> present(L left) {
    try {
        Value v = left();
        if (!v.as_json().is_null()) return v;
    } catch (const MissingValue&) {
    }
    return std::nullopt;
}

// jet:op coalesce_json
template <class L, class R>
Value coalesce_json(L left, R right) {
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
std::string coalesce_string(L left, R right, Work& work) {
    auto v = present(left);
    if (v) return json_as_string(*v, work);
    std::string s = right();
    work.text(s);
    return s;
}

// ---------------------------------------------------------------- math

// Ints in Jet are exact only up to 2^53 on every runtime (JS numbers are doubles), so
// conversions from double reject anything outside that range.
constexpr double MAX_EXACT = 9007199254740991.0;  // 2^53 - 1

inline std::int64_t to_int(double d, const char* what) {
    if (!std::isfinite(d) || d > MAX_EXACT || d < -MAX_EXACT) {
        fail(msg::int_range(what, number_text(d)));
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
    if (lo > hi) fail(msg::clamp_range(std::to_string(lo), std::to_string(hi)));
    return x < lo ? lo : x > hi ? hi : x;
}
// jet:op clamp_double
inline double clamp_double(double x, double lo, double hi) {
    if (lo > hi) fail(msg::clamp_range(number_text(lo), number_text(hi)));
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
    if (n < -15 || n > 15) fail(msg::round_places(n));
    const double f = std::pow(10.0, static_cast<double>(n < 0 ? -n : n));
    const double r = n >= 0 ? std::round(x * f) / f : std::round(x / f) * f;
    return r == 0 ? 0.0 : r;
}

// jet:op pow_int
inline std::int64_t pow_int(std::int64_t a, std::int64_t b) {
    if (b < 0) fail(msg::pow_exponent(b, a));
    std::int64_t r = 1;
    for (std::int64_t base = a, e = b; e > 0; e /= 2) {
        if (e % 2 == 1) r = mul_int(r, base);
        if (e > 1) base = mul_int(base, base);
    }
    return r;
}
// jet:op pow_double
inline double pow_double(double a, double b) {
    // As in JavaScript: a nan exponent, or 1 to an infinite power, is nan (C's pow gives 1).
    if (std::isnan(b) || (std::fabs(a) == 1 && std::isinf(b))) return std::numeric_limits<double>::quiet_NaN();
    return std::pow(a, b);
}

// jet:op sqrt_double
inline double sqrt_double(double a) {
    if (a < 0) fail(msg::sqrt_negative(number_text(a)));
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
    if (i == s.size()) fail(msg::not_an_integer(s));
    for (std::size_t j = i; j < s.size(); ++j)
        if (s[j] < '0' || s[j] > '9') fail(msg::not_an_integer(s));
    std::int64_t v = 0;
    for (std::size_t j = i; j < s.size(); ++j) {
        v = v * 10 + (s[j] - '0');
        if (v > static_cast<std::int64_t>(MAX_EXACT)) fail(msg::integer_text_range(s));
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
    if (!ok || i != n) fail(msg::not_a_number(s));
    const double v = read_double(s[0] == '+' ? s.substr(1) : s);
    if (!std::isfinite(v)) fail(msg::number_text_range(s));
    return v;
}

// jet:op string_of_bool
inline std::string string_of_bool(bool b) { return b ? "true" : "false"; }
// jet:op string_of_int
inline std::string string_of_int(std::int64_t i) { return std::to_string(i); }

// jet:op string_of_double
inline std::string string_of_double(double d) {
    if (!std::isfinite(d)) fail(msg::string_not_finite(number_text(d)));
    return number_text(d);
}
// jet:op string_of_string
inline std::string string_of_string(const std::string& s) { return s; }

}  // namespace jet::detail::ops
