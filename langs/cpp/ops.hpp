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
// jet:ide-only:begin
#pragma once
#include <cmath>
#include <limits>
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
    if (!j.is_array()) fail("json [" + std::to_string(i) + "]: expected an array, got " + kind(j));
    if (i < 0 || static_cast<std::uint64_t>(i) >= j.size())
        fail("index " + std::to_string(i) + " out of range for list of size " + std::to_string(j.size()));
    return Value(j[static_cast<std::size_t>(i)]);
}

// jet:op json_key
inline Value json_key(const json& j, const std::string& k) {
    if (!j.is_object()) fail("json ." + k + ": expected an object, got " + kind(j));
    auto it = j.find(k);
    if (it == j.end()) fail("json has no key '" + k + "'");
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

}  // namespace jet::detail::ops
