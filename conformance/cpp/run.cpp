// Runs the conformance suite against the generated C++ runtime.
// Build: see conformance/cpp/CMakeLists.txt, or
//   c++ -std=c++17 -I dist/cpp/include -I <nlohmann include dir> conformance/cpp/run.cpp -o run-cpp
// Usage: run-cpp <cases dir> [filter]
#include <jet/jet.hpp>

#include <algorithm>
#include <cmath>
#include <regex>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

// Deep equality where numbers compare by value (3 == 3.0).
static bool same(const json& a, const json& b) {
    if (a.is_number() && b.is_number()) return a.get<double>() == b.get<double>();
    if (a.is_array() && b.is_array()) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (!same(a[i], b[i])) return false;
        return true;
    }
    if (a.is_object() && b.is_object()) {
        if (a.size() != b.size()) return false;
        for (const auto& [k, v] : a.items())
            if (!b.contains(k) || !same(v, b[k])) return false;
        return true;
    }
    return a == b;
}

// Test host functions; see conformance/README.md.
static jet::Functions test_functions(const json& names) {
    jet::Functions fns;
    for (const auto& n : names) {
        const std::string name = n.get<std::string>();
        if (name == "matches")
            fns.add(name, "string, string -> bool", [](const json& a) -> json {
                return std::regex_search(a[0].get<std::string>(), std::regex(a[1].get<std::string>()));
            });
        else if (name == "clamp")
            fns.add(name, "double, double, double -> double", [](const json& a) -> json {
                return std::min(std::max(a[0].get<double>(), a[1].get<double>()), a[2].get<double>());
            });
        else if (name == "total_qty")
            fns.add(name, "list<Item> -> int", [](const json& a) -> json {
                std::int64_t s = 0;
                for (const auto& item : a[0]) s += item["qty"].get<std::int64_t>();
                return s;
            });
        else if (name == "point")
            fns.add(name, "int, int -> Point", [](const json& a) -> json { return {{"x", a[0]}, {"y", a[1]}}; });
        else if (name == "bad_result")
            fns.add(name, "int -> int", [](const json&) -> json { return "oops"; });
        else if (name == "fetch")
            fns.add(name, "string -> json", [](const json& a) -> json {
                if (a[0] != "https://api.example/items") return {{"error", "not found"}};
                return json::parse(R"({"data": {"items": [{"name": "apple", "price": 10.5, "tags": ["fruit"]},
                                                          {"name": "bread", "price": 2, "tags": []}],
                                                "count": 2, "next": null}})");
            });
        else if (name == "count_keys")
            fns.add(name, "json -> int", [](const json& a) -> json { return a[0].size(); });
        else if (name == "boom")
            fns.add(name, "int -> int", [](const json&) -> json { throw std::runtime_error("boom"); });
        else
            throw std::runtime_error("unknown test function " + name);
    }
    return fns;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: run-cpp <cases dir> [filter]\n";
        return 2;
    }
    const std::string filter = argc > 2 ? argv[2] : "";
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(argv[1]))
        if (e.path().extension() == ".json" && e.path().filename().string().find(filter) != std::string::npos)
            files.push_back(e.path());
    std::sort(files.begin(), files.end());

    int passed = 0;
    std::vector<std::string> failures;
    for (const auto& path : files) {
        const std::string file = path.filename().string();
        std::ifstream in(path);
        const json suite = json::parse(in);
        std::optional<jet::Program> program;
        try {
            program.emplace(suite["program"], test_functions(suite.value("functions", json::array())));
        } catch (const jet::Error& e) {
            const std::string msg = e.what();
            if (suite.contains("compile_error") && msg.find(suite["compile_error"].get<std::string>()) != std::string::npos)
                ++passed;
            else
                failures.push_back(file + ": load: " + msg);
            continue;
        }
        if (suite.contains("compile_error")) {
            failures.push_back(file + ": expected load error containing '" + suite["compile_error"].get<std::string>() + "'");
            continue;
        }
        for (const auto& c : suite["cases"]) {
            const std::string where = file + " [" + c["name"].get<std::string>() + "]";
            const bool expect_error = c.value("error", false);
            json out;
            try {
                out = program->evaluate(c["inputs"]);
            } catch (const jet::RuntimeError& e) {
                if (expect_error) ++passed;
                else failures.push_back(where + ": threw: " + e.what());
                continue;
            } catch (const std::exception& e) {
                failures.push_back(where + ": threw unexpected exception: " + e.what());
                continue;
            }
            if (expect_error) failures.push_back(where + ": expected an error, got " + out.dump());
            else if (!same(out, c["outputs"])) failures.push_back(where + ": expected " + c["outputs"].dump() + ", got " + out.dump());
            else ++passed;
        }
    }
    for (const auto& f : failures) std::cout << "FAIL " << f << "\n";
    std::cout << "cpp: " << passed << " passed, " << failures.size() << " failed\n";
    return failures.empty() ? 0 : 1;
}
