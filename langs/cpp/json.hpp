// jet::Json: the JSON values programs, inputs and outputs are made of, with a reader and a writer.
// Spliced into jet.hpp by the generator; it is also a normal header, for IDEs.
// jet:ide-only:begin
#pragma once
// jet:ide-only:end
#include <algorithm>
#include <cfloat>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace jet {
inline namespace JET_RELEASE {

namespace detail {
class JsonReader;
}

/** Text that is not JSON, or a jet::Json read as a type it doesn't hold. */
class JsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct JsonMember;

/**
 * A JSON value: what programs, inputs and outputs are made of. Objects keep the order of their members.
 *
 *   jet::Json inputs = {{"country", "DK"}, {"qty", 3}};              // braces make an object
 *   inputs["tags"] = jet::Json::array({"new", "sale"});
 *   int qty = inputs["qty"].get<int>();
 *   std::string text = inputs.dump();                                // and back: jet::Json::parse(text)
 *
 * A number is an int (64 bits) if it has no fraction or exponent and fits, and a double otherwise.
 * Reading a value as the wrong type throws jet::JsonError.
 */
class Json {
public:
    using Array = std::vector<Json>;

    Json() = default;  // null
    Json(const Json&) = default;
    Json(Json&& o) noexcept : v_(std::move(o.v_)) { o.v_ = std::monostate(); }
    Json& operator=(const Json&) = default;
    Json& operator=(Json&& o) noexcept {
        if (this == &o) return *this;
        v_ = std::move(o.v_);
        o.v_ = std::monostate();
        return *this;
    }
    ~Json() = default;
    Json(std::nullptr_t) {}
    template <class T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0>
    Json(T x) {
        if constexpr (std::is_same_v<T, bool>) {
            v_ = x;
        } else if constexpr (std::is_floating_point_v<T>) {
            v_ = static_cast<double>(x);
        } else {
            if constexpr (std::is_unsigned_v<T> && sizeof(T) >= sizeof(std::int64_t)) {
                if (x > static_cast<T>(std::numeric_limits<std::int64_t>::max())) {
                    v_ = static_cast<double>(x);
                    return;
                }
            }
            v_ = static_cast<std::int64_t>(x);
        }
    }
    Json(const char* s) : v_(std::string(s)) {}
    Json(std::string_view s) : v_(std::string(s)) {}
    Json(std::string s) : v_(std::move(s)) {}
    Json(Array items) : v_(std::move(items)) {}
    /** An array of anything a Json can be made of, such as a std::vector<std::string>. */
    template <class T, std::enable_if_t<!std::is_same_v<T, Json> && std::is_convertible_v<const T&, Json>, int> = 0>
    Json(const std::vector<T>& items) {
        Array out;
        out.reserve(items.size());
        for (const T& x : items) out.push_back(Json(x));
        v_ = std::move(out);
    }
    /** An object: {{"key", value}, ...}. A repeated key keeps the last value. */
    Json(std::initializer_list<JsonMember> members);

    static Json array(std::initializer_list<Json> items = {}) { return Json(Array(items)); }
    static Json object();
    /** Parses JSON text (RFC 8259, UTF-8). Throws jet::JsonError. A repeated key keeps the last value. */
    static Json parse(std::string_view text);
    /** Compact JSON text. NaN and infinities, which JSON cannot hold, become null. */
    std::string dump() const {
        std::string out;
        write(out);
        return out;
    }

    bool is_null() const { return std::holds_alternative<std::monostate>(v_); }
    bool is_bool() const { return std::holds_alternative<bool>(v_); }
    bool is_int() const { return std::holds_alternative<std::int64_t>(v_); }
    bool is_double() const { return std::holds_alternative<double>(v_); }
    bool is_number() const { return is_int() || is_double(); }
    bool is_string() const { return std::holds_alternative<std::string>(v_); }
    bool is_array() const { return std::holds_alternative<Array>(v_); }
    bool is_object() const { return std::holds_alternative<ObjectBox>(v_); }
    /** "null", "boolean", "number", "string", "array" or "object". */
    const char* type_name() const {
        static const char* const names[] = {"null", "boolean", "number", "number", "string", "array", "object"};
        return names[v_.index()];
    }

    /** The value as a bool, a number type or a std::string. A double is only read as an integer if it is whole and fits. */
    template <class T>
    T get() const {
        if constexpr (std::is_same_v<T, bool>) {
            return as<bool>("boolean");
        } else if constexpr (std::is_integral_v<T>) {
            std::int64_t i = 0;
            if (const auto* d = std::get_if<double>(&v_)) {
                if (!whole(*d)) throw JsonError("expected an integer, got " + dump());
                i = static_cast<std::int64_t>(*d);
            } else {
                i = as<std::int64_t>("number");
            }
            const T out = static_cast<T>(i);
            if (static_cast<std::int64_t>(out) != i || (out < T(0)) != (i < 0)) throw JsonError("integer out of range: " + dump());
            return out;
        } else if constexpr (std::is_floating_point_v<T>) {
            if (const auto* i = std::get_if<std::int64_t>(&v_)) return static_cast<T>(*i);
            return static_cast<T>(as<double>("number"));
        } else {
            static_assert(std::is_same_v<T, std::string>, "jet::Json::get: use bool, a number type or std::string");
            return as<std::string>("string");
        }
    }
    /** The string in place, without copying it. */
    const std::string& string() const { return as<std::string>("string"); }

    /** Elements of an array, members of an object, 0 for null, and 1 for anything else. */
    std::size_t size() const;
    bool empty() const { return size() == 0; }

    /** An array's elements: `for (const jet::Json& x : j)`. */
    Array::const_iterator begin() const { return as<Array>("array").begin(); }
    Array::const_iterator end() const { return as<Array>("array").end(); }
    /** An object's members, in order: `for (const auto& [key, value] : j.items())`. */
    const std::vector<JsonMember>& items() const;

    /** An array's element. Throws if there is none. */
    template <class I, std::enable_if_t<std::is_integral_v<I>, int> = 0>
    const Json& operator[](I i) const {
        const Array& a = as<Array>("array");
        if (i < I(0) || static_cast<std::size_t>(i) >= a.size()) throw JsonError("no element " + std::to_string(i));
        return a[static_cast<std::size_t>(i)];
    }
    template <class I, std::enable_if_t<std::is_integral_v<I>, int> = 0>
    Json& operator[](I i) {
        return const_cast<Json&>(std::as_const(*this)[i]);
    }
    /** An object's member. Throws if there is none; use find() or contains() when there may not be. */
    const Json& operator[](std::string_view key) const {
        as<ObjectBox>("object");
        if (const Json* found = find(key)) return *found;
        throw JsonError("no member '" + std::string(key) + "'");
    }
    /** An object's member, added (as null) if there is none. A null becomes an object first. */
    Json& operator[](std::string_view key);
    /** An object's member, or nullptr if there is none or this isn't an object. */
    const Json* find(std::string_view key) const;
    bool contains(std::string_view key) const { return find(key) != nullptr; }

    /** Adds an element to an array. A null becomes an array first. */
    void push_back(Json x) {
        if (is_null()) v_ = Array();
        as<Array>("array");
        std::get<Array>(v_).push_back(std::move(x));
    }

    /** Numbers compare by value (3 equals 3.0), and objects whatever the order of their members. */
    friend bool operator==(const Json& a, const Json& b) { return a.equals(b); }
    friend bool operator!=(const Json& a, const Json& b) { return !a.equals(b); }

    /** Whether d is a whole number that fits in 64 bits. Not -2^63, which is also what -2^63 - 1 is rounded to. */
    static bool whole(double d) { return std::trunc(d) == d && d > -9223372036854775808.0 && d < 9223372036854775808.0; }

private:
    friend class detail::JsonReader;

    struct Object;
    /** Owns an Object. JsonMember holds a Json, so an Object can't be a part of one directly. */
    class ObjectBox {
    public:
        ObjectBox();
        ObjectBox(const ObjectBox& o);
        ObjectBox(ObjectBox&& o) noexcept;
        ObjectBox& operator=(const ObjectBox& o);
        ObjectBox& operator=(ObjectBox&& o) noexcept;
        ~ObjectBox();
        Object& operator*() const { return *object_; }
        Object* operator->() const { return object_.get(); }

    private:
        std::unique_ptr<Object> object_;
    };

    std::variant<std::monostate, bool, std::int64_t, double, std::string, Array, ObjectBox> v_;

    template <class T>
    const T& as(const char* wanted) const {
        if (const T* x = std::get_if<T>(&v_)) return *x;
        throw JsonError(std::string("expected ") + wanted + ", got " + type_name());
    }
    bool equals(const Json& b) const;
    void write(std::string& out) const;
    static void write_string(std::string& out, std::string_view s);
};

/** One member of an object. */
struct JsonMember {
    std::string key;
    Json value;
};

struct Json::Object {
    std::vector<JsonMember> members;
    /** Positions in `members` by key, kept only for objects too big to search one by one. */
    std::vector<std::uint32_t> by_key;

    static constexpr std::size_t small = 16;
    const Json* find(std::string_view key) const;
    /** The member with this key, added if there is none. */
    Json& at(std::string_view key);
    /** Drops repeated keys (the first keeps its place and gets the last value) and fills in by_key. */
    void finish();
    std::vector<std::uint32_t>::const_iterator lower(std::string_view key) const;
};

inline Json::ObjectBox::ObjectBox() : object_(std::make_unique<Object>()) {}
inline Json::ObjectBox::ObjectBox(const ObjectBox& o) : object_(std::make_unique<Object>(*o.object_)) {}
inline Json::ObjectBox::ObjectBox(ObjectBox&& o) noexcept = default;
inline Json::ObjectBox& Json::ObjectBox::operator=(const ObjectBox& o) { return *this = ObjectBox(o); }
inline Json::ObjectBox& Json::ObjectBox::operator=(ObjectBox&& o) noexcept = default;
inline Json::ObjectBox::~ObjectBox() = default;

namespace detail {

/**
 * The bytes of the UTF-8 character at s[i], or 0 if it is not valid: cut off, overlong, or half of a
 * surrogate pair.
 */
inline std::size_t utf8_size(std::string_view s, std::size_t i) {
    const auto at = [&](std::size_t k) { return k < s.size() ? static_cast<unsigned char>(s[k]) : 0U; };
    const auto more = [&](std::size_t k) { return (at(k) & 0xC0U) == 0x80U; };
    const unsigned a = at(i), b = at(i + 1);
    if (a < 0x80) return 1;
    if (a >= 0xC2 && a <= 0xDF) return more(i + 1) ? 2 : 0;
    if (a >= 0xE0 && a <= 0xEF)
        return more(i + 1) && more(i + 2) && !(a == 0xE0 && b < 0xA0) && !(a == 0xED && b >= 0xA0) ? 3 : 0;
    if (a >= 0xF0 && a <= 0xF4)
        return more(i + 1) && more(i + 2) && more(i + 3) && !(a == 0xF0 && b < 0x90) && !(a == 0xF4 && b >= 0x90) ? 4 : 0;
    return 0;
}

inline void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

/**
 * The double nearest to a decimal number (digits, an optional fraction and exponent, an optional
 * minus), never read with the app's locale. Infinite if it is too big.
 */
inline double read_double(std::string_view text) {
    // Up to 2^53 times or divided by a power of ten up to 10^22: both are exact, so one operation
    // rounds correctly (Clinger's fast path). That is nearly every number in practice.
    static constexpr double pow10[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                       1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
    std::size_t i = 0;
    const auto digit = [&] { return i < text.size() && text[i] >= '0' && text[i] <= '9'; };
    const bool negative = !text.empty() && text[0] == '-';
    if (negative) ++i;
    std::uint64_t m = 0;
    int digits = 0;  // significant ones, up to 19: more might not fit in m
    long exp = 0;
    const auto run = [&](bool fraction) {
        for (; digit(); ++i) {
            if (digits < 19) m = m * 10 + static_cast<std::uint64_t>(text[i] - '0');
            if (m != 0) ++digits;
            if (fraction) --exp;
        }
    };
    run(false);
    if (i < text.size() && text[i] == '.') {
        ++i;
        run(true);
    }
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        const bool minus = i < text.size() && text[i] == '-';
        if (i < text.size() && (minus || text[i] == '+')) ++i;
        long e = 0;
        for (; digit(); ++i)
            if (e < 100000) e = e * 10 + (text[i] - '0');
        exp += minus ? -e : e;
    }
    if (m == 0) return negative ? -0.0 : 0.0;
#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
    if (digits <= 19 && m <= (std::uint64_t{1} << 53) && exp >= -22 && exp <= 22) {
        const double x = static_cast<double>(m), p = pow10[exp < 0 ? -exp : exp];
        const double d = exp < 0 ? x / p : x * p;
        return negative ? -d : d;
    }
#else
    (void)pow10;
#endif
    // Too big or too small for a double: from_chars and streams don't agree on what they give then.
    const long magnitude = exp + digits;  // the number is below 10^magnitude, and at least a tenth of that
    if (magnitude > 310) return negative ? -HUGE_VAL : HUGE_VAL;
    if (magnitude < -330) return negative ? -0.0 : 0.0;
    double d = 0;
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
    if (std::from_chars(text.data(), text.data() + text.size(), d).ec == std::errc()) return d;
    d = magnitude > 0 ? HUGE_VAL : 0.0;
    return negative ? -d : d;
#else
    std::istringstream in{std::string(text)};
    in.imbue(std::locale::classic());
    in >> d;
    if (in.fail() && std::fabs(d) > 1) return negative ? -HUGE_VAL : HUGE_VAL;
    return d;
#endif
}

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
        sci = os.str();
        if (read_double(sci) == d) break;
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

}  // namespace detail

inline std::vector<std::uint32_t>::const_iterator Json::Object::lower(std::string_view key) const {
    return std::lower_bound(by_key.begin(), by_key.end(), key, [&](std::uint32_t i, std::string_view k) { return members[i].key < k; });
}

inline const Json* Json::Object::find(std::string_view key) const {
    if (members.size() <= small) {
        for (const JsonMember& m : members)
            if (m.key == key) return &m.value;
        return nullptr;
    }
    const auto it = lower(key);
    return it != by_key.end() && members[*it].key == key ? &members[*it].value : nullptr;
}

inline Json& Json::Object::at(std::string_view key) {
    if (const Json* found = find(key)) return const_cast<Json&>(*found);
    members.push_back(JsonMember{std::string(key), Json()});
    if (members.size() == small + 1) finish();
    else if (members.size() > small) by_key.insert(lower(key), static_cast<std::uint32_t>(members.size() - 1));
    return members.back().value;
}

inline void Json::Object::finish() {
    if (members.size() <= small) {
        for (std::size_t i = 1; i < members.size(); ++i)
            for (std::size_t j = 0; j < i; ++j)
                if (members[i].key == members[j].key) {
                    members[j].value = std::move(members[i].value);
                    members.erase(members.begin() + static_cast<std::ptrdiff_t>(i--));
                    break;
                }
        return;
    }
    by_key.resize(members.size());
    for (std::size_t i = 0; i < by_key.size(); ++i) by_key[i] = static_cast<std::uint32_t>(i);
    std::sort(by_key.begin(), by_key.end(), [&](std::uint32_t a, std::uint32_t b) {
        const int c = members[a].key.compare(members[b].key);
        return c != 0 ? c < 0 : a < b;
    });
    std::vector<bool> repeated(members.size());
    bool any = false;
    for (std::size_t i = 0, first = 0; i < by_key.size(); ++i) {
        if (i == first || members[by_key[i]].key != members[by_key[first]].key) {
            first = i;
            continue;
        }
        members[by_key[first]].value = std::move(members[by_key[i]].value);
        repeated[by_key[i]] = any = true;
    }
    if (!any) return;
    std::vector<JsonMember> kept;
    for (std::size_t i = 0; i < members.size(); ++i)
        if (!repeated[i]) kept.push_back(std::move(members[i]));
    members = std::move(kept);
    by_key.clear();
    if (members.size() > small) finish();
}

inline Json::Json(std::initializer_list<JsonMember> members) {
    ObjectBox o;
    o->members.assign(members.begin(), members.end());
    o->finish();
    v_ = std::move(o);
}

inline Json Json::object() {
    Json j;
    j.v_ = ObjectBox();
    return j;
}

inline std::size_t Json::size() const {
    if (const auto* a = std::get_if<Array>(&v_)) return a->size();
    if (const auto* o = std::get_if<ObjectBox>(&v_)) return (*o)->members.size();
    return is_null() ? 0 : 1;
}

inline const std::vector<JsonMember>& Json::items() const { return as<ObjectBox>("object")->members; }

inline const Json* Json::find(std::string_view key) const {
    const auto* o = std::get_if<ObjectBox>(&v_);
    return o ? (*o)->find(key) : nullptr;
}

inline Json& Json::operator[](std::string_view key) {
    if (is_null()) v_ = ObjectBox();
    return as<ObjectBox>("object")->at(key);
}

inline bool Json::equals(const Json& b) const {
    if (is_number() && b.is_number()) {
        if (is_int() && b.is_int()) return std::get<std::int64_t>(v_) == std::get<std::int64_t>(b.v_);
        return get<double>() == b.get<double>();
    }
    if (v_.index() != b.v_.index()) return false;
    if (const auto* x = std::get_if<bool>(&v_)) return *x == std::get<bool>(b.v_);
    if (const auto* s = std::get_if<std::string>(&v_)) return *s == std::get<std::string>(b.v_);
    if (const auto* a = std::get_if<Array>(&v_)) return *a == std::get<Array>(b.v_);
    if (is_object()) {
        if (size() != b.size()) return false;
        for (const JsonMember& m : items()) {
            const Json* other = b.find(m.key);
            if (!other || !m.value.equals(*other)) return false;
        }
    }
    return true;
}

inline void Json::write_string(std::string& out, std::string_view s) {
    out += '"';
    std::size_t done = 0;
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c >= 0x20 && c < 0x80 && c != '"' && c != '\\') {
            ++i;
            continue;
        }
        if (c >= 0x80) {
            if (const std::size_t n = detail::utf8_size(s, i)) {
                i += n;
                continue;
            }
        }
        out.append(s, done, i - done);
        done = ++i;
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c >= 0x80) out += "\xEF\xBF\xBD";  // not UTF-8, which JSON has to be: U+FFFD
            else (out += c < 0x10 ? "\\u000" : "\\u001") += "0123456789abcdef"[c & 0xF];
        }
    }
    out.append(s, done, std::string_view::npos);
    out += '"';
}

inline void Json::write(std::string& out) const {
    if (is_null()) {
        out += "null";
    } else if (const auto* b = std::get_if<bool>(&v_)) {
        out += *b ? "true" : "false";
    } else if (const auto* i = std::get_if<std::int64_t>(&v_)) {
        char buf[24];
        out.append(buf, std::to_chars(buf, buf + sizeof buf, *i).ptr);
    } else if (const auto* d = std::get_if<double>(&v_)) {
        if (!std::isfinite(*d)) {
            out += "null";
            return;
        }
        // A whole double keeps a fraction, so that it is read back as a double.
        const std::string text = *d == 0 && std::signbit(*d) ? "-0" : detail::number_text(*d);
        out += text;
        if (text.find_first_of(".e") == std::string::npos) out += ".0";
    } else if (const auto* s = std::get_if<std::string>(&v_)) {
        write_string(out, *s);
    } else if (const auto* a = std::get_if<Array>(&v_)) {
        out += '[';
        for (std::size_t k = 0; k < a->size(); ++k) {
            if (k) out += ',';
            (*a)[k].write(out);
        }
        out += ']';
    } else {
        out += '{';
        const std::vector<JsonMember>& members = items();
        for (std::size_t k = 0; k < members.size(); ++k) {
            if (k) out += ',';
            write_string(out, members[k].key);
            out += ':';
            members[k].value.write(out);
        }
        out += '}';
    }
}

namespace detail {

/** A strict JSON reader. Every method but the constructor throws jet::JsonError if the text is wrong. */
class JsonReader {
public:
    /** JSON nests at most this deep, so that no text can exhaust the stack. */
    static constexpr int max_depth = 512;

    explicit JsonReader(std::string_view text) : s_(text) {}

    /** The next character that isn't white space, or 0 at the end. */
    char peek() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\n' || s_[i_] == '\r' || s_[i_] == '\t')) ++i_;
        return i_ < s_.size() ? s_[i_] : '\0';
    }

    /** Checks that nothing follows. */
    void finish() {
        peek();
        if (i_ < s_.size()) unexpected("the end");
    }

    /** Reads c if it is next. */
    bool accept(char c) {
        if (peek() != c || i_ >= s_.size()) return false;
        ++i_;
        return true;
    }

    /** After an element: whether a comma follows, or else the list or object ends. */
    bool more(char close) {
        if (accept(',')) return true;
        if (accept(close)) return false;
        unexpected(close == ']' ? "',' or ']'" : "',' or '}'");
    }

    /** A member's key and the colon. Valid until the next string is read. */
    std::string_view key() {
        if (peek() != '"') unexpected("a string key");
        const std::string_view k = string();
        if (!accept(':')) unexpected("':'");
        return k;
    }

    /** Valid until the next string is read. */
    std::string_view string() {
        const std::size_t start = ++i_;
        plain();
        if (s_[i_] == '"') return s_.substr(start, i_++ - start);  // no escapes: the common case
        buf_.assign(s_, start, i_ - start);
        while (s_[i_] != '"') {
            escape();
            const std::size_t from = i_;
            plain();
            buf_.append(s_, from, i_ - from);
        }
        ++i_;
        return buf_;
    }

    struct Number {
        bool is_int;
        std::int64_t i;
        double d;
    };
    Number number() {
        const char c = peek();
        if (c != '-' && (c < '0' || c > '9')) unexpected("a value");
        const std::size_t start = i_;
        if (s_[i_] == '-') ++i_;
        // Up to 18 digits can't overflow; longer ints go through from_chars.
        std::int64_t v = 0;
        const std::size_t first = i_;
        if (i_ < s_.size() && s_[i_] == '0') ++i_;
        else
            v = digits();
        const std::size_t count = i_ - first;
        bool is_int = true;
        if (i_ < s_.size() && s_[i_] == '.') {
            is_int = false;
            ++i_;
            digits();
        }
        if (i_ < s_.size() && (s_[i_] == 'e' || s_[i_] == 'E')) {
            is_int = false;
            ++i_;
            if (i_ < s_.size() && (s_[i_] == '+' || s_[i_] == '-')) ++i_;
            digits();
        }
        const std::string_view text = s_.substr(start, i_ - start);
        if (is_int && count <= 18) return {true, text[0] == '-' ? -v : v, 0};
        if (is_int && std::from_chars(text.data(), text.data() + text.size(), v).ec == std::errc()) return {true, v, 0};
        const double d = detail::read_double(text);
        if (!std::isfinite(d)) fail("number out of range", start);
        return {false, 0, d};
    }

    /** true, false or null: checks the whole word. */
    void word(std::string_view w) {
        if (s_.compare(i_, w.size(), w) != 0) unexpected("a value");
        i_ += w.size();
    }

    Json value(int depth = 1) {
        Json out;
        switch (peek()) {
        case '{': {
            nest(depth);
            Json::ObjectBox o;
            if (!accept('}')) {
                do {
                    std::string k(key());
                    o->members.push_back(JsonMember{std::move(k), value(depth + 1)});
                } while (more('}'));
                o->finish();
            }
            out.v_ = std::move(o);
            break;
        }
        case '[': {
            nest(depth);
            Json::Array a;
            if (!accept(']')) {
                do a.push_back(value(depth + 1));
                while (more(']'));
            }
            out.v_ = std::move(a);
            break;
        }
        case '"': out.v_ = std::string(string()); break;
        case 't': word("true"); out.v_ = true; break;
        case 'f': word("false"); out.v_ = false; break;
        case 'n': word("null"); break;
        default:
            if (const Number n = number(); n.is_int) out.v_ = n.i;
            else out.v_ = n.d;
        }
        return out;
    }

    /** Reads a value without keeping it. */
    void skip(int depth = 1) {
        switch (peek()) {
        case '{':
            nest(depth);
            if (accept('}')) return;
            do {
                key();
                skip(depth + 1);
            } while (more('}'));
            return;
        case '[':
            nest(depth);
            if (accept(']')) return;
            do skip(depth + 1);
            while (more(']'));
            return;
        case '"': string(); return;
        case 't': word("true"); return;
        case 'f': word("false"); return;
        case 'n': word("null"); return;
        default: number();
        }
    }

private:
    std::string_view s_;
    std::size_t i_ = 0;
    std::string buf_;  // a string with escapes, decoded

    [[noreturn]] static void fail(const std::string& what, std::size_t at) { throw JsonError(what + " at offset " + std::to_string(at)); }
    [[noreturn]] void unexpected(const char* wanted) {
        std::string found = "end of text";
        if (i_ < s_.size()) found = "'" + std::string(s_.substr(i_, std::max<std::size_t>(1, detail::utf8_size(s_, i_)))) + "'";
        fail(std::string("expected ") + wanted + " but found " + found, i_);
    }

    void nest(int depth) {
        if (depth > max_depth) fail("nested more than " + std::to_string(max_depth) + " levels deep", i_);
        ++i_;
    }

    /** One or more digits; the value is only right for up to 18. */
    std::int64_t digits() {
        std::uint64_t v = 0;
        const std::size_t start = i_;
        for (; i_ < s_.size() && s_[i_] >= '0' && s_[i_] <= '9'; ++i_) v = v * 10 + static_cast<std::uint64_t>(s_[i_] - '0');
        if (i_ == start) unexpected("a digit");
        return static_cast<std::int64_t>(v);
    }

    /** Skips the characters of a string up to its end or an escape. */
    void plain() {
        for (;;) {
            if (i_ >= s_.size()) fail("unterminated string", i_);
            const auto c = static_cast<unsigned char>(s_[i_]);
            if (c == '"' || c == '\\') return;
            if (c < 0x20) fail("control character in a string", i_);
            if (c < 0x80) {
                ++i_;
                continue;
            }
            const std::size_t n = detail::utf8_size(s_, i_);
            if (n == 0) fail("invalid UTF-8", i_);
            i_ += n;
        }
    }

    std::uint32_t hex() {
        std::uint32_t v = 0;
        for (int k = 0; k < 4; ++k, ++i_) {
            const char c = i_ < s_.size() ? s_[i_] : '\0';
            if (c >= '0' && c <= '9') v = v * 16 + static_cast<std::uint32_t>(c - '0');
            else if ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) v = v * 16 + static_cast<std::uint32_t>((c | 0x20) - 'a' + 10);
            else fail("invalid \\u escape", i_);
        }
        return v;
    }

    /** Decodes the escape at i_ into buf_. */
    void escape() {
        const std::size_t start = i_++;
        const char c = i_ < s_.size() ? s_[i_++] : '\0';
        switch (c) {
        case '"': case '\\': case '/': buf_ += c; return;
        case 'b': buf_ += '\b'; return;
        case 'f': buf_ += '\f'; return;
        case 'n': buf_ += '\n'; return;
        case 'r': buf_ += '\r'; return;
        case 't': buf_ += '\t'; return;
        case 'u': break;
        default: fail("invalid escape", start);
        }
        std::uint32_t cp = hex();
        if (cp >= 0xD800 && cp <= 0xDBFF && s_.compare(i_, 2, "\\u") == 0) {
            i_ += 2;
            const std::uint32_t low = hex();
            if (low < 0xDC00 || low > 0xDFFF) fail("invalid \\u escape", start);
            cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
        }
        if (cp >= 0xD800 && cp <= 0xDFFF) fail("invalid \\u escape", start);  // half a surrogate pair
        append_utf8(buf_, cp);
    }
};

}  // namespace detail

inline Json Json::parse(std::string_view text) {
    detail::JsonReader reader(text);
    Json out = reader.value();
    reader.finish();
    return out;
}

}  // namespace JET_RELEASE
}  // namespace jet
