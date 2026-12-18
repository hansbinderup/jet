// Runtime values for the C++ runtime. Spliced into jet.hpp by the generator;
// it is also a normal header so that ops.hpp can be edited with full IDE help.
// jet:ide-only:begin
#pragma once
// jet:ide-only:end
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

namespace jet {

/** Evaluation failed (invalid input, division by zero, index out of range, ...). */
class RuntimeError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

namespace detail {

using json = nlohmann::json;

[[noreturn]] inline void fail(const std::string& msg) { throw RuntimeError(msg); }

/** Missing data in a json access chain (no such key, index out of range, null on the way). `??` catches it. */
class MissingValue : public RuntimeError {
public:
    using RuntimeError::RuntimeError;
};

[[noreturn]] inline void fail_missing(const std::string& msg) { throw MissingValue(msg); }

class Value;
using List = std::vector<Value>;

/** A runtime value. Records are stored as a List of their fields in declaration order. */
class Value {
public:
    Value() : v_(false) {}
    Value(bool b) : v_(b) {}
    Value(std::int64_t i) : v_(i) {}
    Value(double d) : v_(d) {}
    Value(std::string s) : v_(std::move(s)) {}
    Value(List l) : v_(std::make_shared<const List>(std::move(l))) {}
    explicit Value(json j) : v_(std::make_shared<const json>(std::move(j))) {}

    bool as_bool() const { return std::get<bool>(v_); }
    std::int64_t as_int() const { return std::get<std::int64_t>(v_); }
    /** Accepts int too: int values are promoted to double wherever a double is expected. */
    double as_double() const {
        if (auto i = std::get_if<std::int64_t>(&v_)) return static_cast<double>(*i);
        return std::get<double>(v_);
    }
    bool is_string() const { return std::holds_alternative<std::string>(v_); }
    const std::string& as_string() const { return std::get<std::string>(v_); }
    const List& as_list() const { return *std::get<std::shared_ptr<const List>>(v_); }
    const json& as_json() const { return *std::get<std::shared_ptr<const json>>(v_); }

private:
    std::variant<bool, std::int64_t, double, std::string, std::shared_ptr<const List>, std::shared_ptr<const json>> v_;
};

}  // namespace detail
}  // namespace jet
