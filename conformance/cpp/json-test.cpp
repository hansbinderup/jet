// Tests jet::Json, the C++ runtime's own JSON values, reader and writer. The conformance cases and
// the fuzzer (fuzz/cpp, against nlohmann/json) cover the reader; this covers the rest of its API.
#include <jet/jet.hpp>

#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using jet::Json;

static int failed = 0;

static void check(bool ok, const char* what, int line) {
    if (ok) return;
    ++failed;
    std::cout << "FAIL json-test.cpp:" << line << ": " << what << "\n";
}
#define CHECK(x) check((x), #x, __LINE__)

template <class F>
static std::string error(F f) {
    try {
        f();
    } catch (const jet::JsonError& e) {
        return e.what();
    }
    return "no error";
}

static bool rejects(const std::string& text) {
    return error([&] { Json::parse(text); }) != "no error";
}

/** What a number is written as after it is read. */
static std::string again(const std::string& number) { return Json::parse(number).dump(); }

int main() {
    // Making values
    CHECK(Json().dump() == "null" && Json(nullptr).is_null() && Json(true).is_bool() && Json("x").is_string());
    CHECK(Json(1).is_int() && Json(1.0F).is_double() && Json(std::uint8_t{200}).get<int>() == 200);
    CHECK(Json(std::numeric_limits<std::uint64_t>::max()).is_double());
    CHECK(Json(std::vector<std::string>{"a", "b"}).dump() == R"(["a","b"])");
    const Json order = {{"sku", "A-1"}, {"tags", Json::array({"x", 2, nullptr})}, {"at", {{"x", 1}, {"y", 2.5}}}};
    CHECK(order.dump() == R"({"sku":"A-1","tags":["x",2,null],"at":{"x":1,"y":2.5}})");
    CHECK((Json{{"a", 1}, {"b", 2}, {"a", 3}}.dump() == R"({"a":3,"b":2})"));

    // Reading them
    CHECK(order["sku"].get<std::string>() == "A-1" && order["at"]["y"].get<double>() == 2.5 && order["tags"][1].get<int>() == 2);
    CHECK(order.size() == 3 && order["tags"].size() == 3 && Json().empty() && Json(5).size() == 1);
    CHECK(order.find("nope") == nullptr && !order.contains("nope") && order.contains("at") && !Json(1).contains("a"));
    CHECK(Json(3.0).get<int>() == 3 && Json(3).get<double>() == 3.0);
    CHECK(error([&] { order["nope"]; }) == "no member 'nope'");
    CHECK(error([&] { order["tags"][3]; }) == "no element 3" && error([&] { order["tags"][-1]; }) == "no element -1");
    CHECK(error([&] { order["sku"].get<int>(); }) == "expected number, got string");
    CHECK(error([&] { Json(3.5).get<int>(); }) == "expected an integer, got 3.5");
    CHECK(error([&] { Json(300).get<std::uint8_t>(); }) == "integer out of range: 300");
    CHECK(error([&] { Json(-1).get<std::uint64_t>(); }) == "integer out of range: -1");
    CHECK(error([&] { Json(1).items(); }) == "expected object, got number");

    // Changing them
    Json j;
    j["a"]["b"] = 1;
    j["list"].push_back(1);
    j["list"].push_back("two");
    j["list"][0] = false;
    CHECK(j.dump() == R"({"a":{"b":1},"list":[false,"two"]})");
    CHECK(error([&] { j.push_back(1); }) == "expected array, got object");

    // Comparing
    CHECK(Json(3) == Json(3.0) && Json(3) != Json("3") && Json() != Json(false));
    const Json ab = {{"a", 1}, {"b", 2}}, ba = {{"b", 2}, {"a", 1}}, bb = {{"b", 1}, {"a", 2}};
    CHECK(ab == ba && ab != bb);

    // Big objects are indexed; they must behave as small ones.
    Json big = Json::object();
    std::string text = "{";
    for (int i = 0; i < 1000; ++i) {
        const std::string key = "k" + std::to_string(i * 7919 % 1000);
        big[key] = i;
        text += "\"" + key + "\":-1,\"" + key + "\":" + std::to_string(i) + ",";
    }
    text.back() = '}';
    CHECK(big.size() == 1000 && Json::parse(text) == big && Json::parse(text).dump() == big.dump());
    CHECK(big["k0"] == 0 && big["k919"] == 1 && !big.contains("k1000") && big.items()[1].key == "k919");
    Json seventeen = Json::object();
    for (int i = 0; i < 17; ++i) seventeen["k" + std::to_string(i % 16)] = i;
    CHECK(seventeen.size() == 16 && seventeen["k0"] == 16);

    // Numbers
    CHECK(again("9223372036854775807") == "9223372036854775807" && again("-9223372036854775808") == "-9223372036854775808");
    CHECK(Json::parse("9223372036854775808").is_double() && Json::parse("1e2").is_double() && Json::parse("-0").is_int());
    CHECK(again("1.0") == "1.0" && again("-0.0") == "-0.0" && again("0.1") == "0.1" && again("1e23") == "1e+23");
    CHECK(again("123456789012345678901234567890") == "1.2345678901234568e+29");
    CHECK(again("1.7976931348623157e308") == "1.7976931348623157e+308" && again("5e-324") == "5e-324");
    CHECK(again("2.2250738585072011e-308") == "2.225073858507201e-308" && again("1e-400") == "0.0");
    CHECK(again("0.30000000000000004") == "0.30000000000000004" && again("9007199254740993.0") == "9007199254740992.0");
    CHECK(again("0." + std::string(400, '0') + "1e401") == "1.0" && again("1" + std::string(400, '0') + "e-400") == "1.0");
    CHECK(Json(std::numeric_limits<double>::quiet_NaN()).dump() == "null" && Json(HUGE_VAL).dump() == "null");
    for (const char* bad : {"1e999", "-1e999", "01", "-", "1.", ".5", "1e", "+1", "NaN", "0x1"}) CHECK(rejects(bad));

    // Strings
    CHECK(Json::parse(R"("\u00e6\ud83d\ude00\/\b\f\n\r\t\"\\")").string() == "\xC3\xA6\xF0\x9F\x98\x80/\b\f\n\r\t\"\\");
    CHECK(Json(std::string("\x01\x1F\"\\\n\0", 6)).dump() == R"("\u0001\u001f\"\\\n\u0000")");
    CHECK(Json("a\xFF\xC3").dump() == "\"a\xEF\xBF\xBD\xEF\xBF\xBD\"");  // not UTF-8
    for (const char* bad : {"\"a", "\"\\x\"", "\"\\u12\"", "\"\\ud800\"", "\"\\udc00\"", "\"\\ud800\\u0041\"", "\"\n\"", "\"\xC0\x80\"", "\"\xED\xA0\x80\""})
        CHECK(rejects(bad));

    // Structure
    for (const char* bad : {"", " ", "[", "[1", "[1,]", "[1 2]", "{", "{a:1}", "{\"a\"}", "{\"a\":1,}", "tru", "nulll", "[] []", "'a'"}) CHECK(rejects(bad));
    CHECK(error([] { Json::parse("[1,"); }) == "expected a value but found end of text at offset 3");
    CHECK(error([] { Json::parse("{\"a\" 1}"); }) == "expected ':' but found '1' at offset 5");
    CHECK(!rejects(std::string(512, '[') + std::string(512, ']')) && rejects(std::string(513, '[') + std::string(513, ']')));

    std::cout << "json: " << (failed ? std::to_string(failed) + " failed" : "passed") << "\n";
    return failed ? 1 : 0;
}
