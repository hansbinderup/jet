// Runs cases for fuzz/compare/compare.py, which explains the protocol, on the C++ runtime.
#include <jet/jet.hpp>

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>

using jet::Json;

static jet::Functions make_functions() {
    jet::Functions f;
    f.add("limit", "double, double, double -> double", [](const Json& a) -> Json {
        const double x = a[0].get<double>(), lo = a[1].get<double>(), hi = a[2].get<double>();
        return x < lo ? lo : x > hi ? hi : x;
    });
    f.add("count_keys", "json -> int", [](const Json& a) -> Json { return a[0].is_object() || a[0].is_array() ? a[0].size() : 0; });
    f.add("echo", "json -> json", [](const Json& a) -> Json { return a[0]; });
    f.add("bad_result", "int -> int", [](const Json&) -> Json { return "oops"; });
    f.add("boom", "int -> int", [](const Json&) -> Json { throw std::runtime_error("boom"); });
    return f;
}

static std::string run(const std::string& program, const std::string& inputs, std::uint64_t max_work) {
    static const jet::Functions functions = make_functions();
    try {
        const auto problems = jet::validate_text(program, functions);
        if (!problems.empty()) {
            Json list = Json::array();
            for (const auto& p : problems) list.push_back(p.to_json());
            return Json{{"problems", list}}.dump();
        }
        return "{\"outputs\":" + jet::Program::parse(program, functions, max_work).evaluate_text(inputs) + "}";
    } catch (const jet::RuntimeError& e) {
        return Json{{"error", e.what()}}.dump();
    } catch (const std::exception& e) {
        return Json{{"crash", e.what()}}.dump();
    }
}

int main() {
    for (std::string line; std::getline(std::cin, line);) {
        const std::size_t tab = line.find('\t'), last = line.rfind('\t');
        std::cout << run(line.substr(0, tab), line.substr(tab + 1, last - tab - 1), std::stoull(line.substr(last + 1))) << std::endl;
    }
}
