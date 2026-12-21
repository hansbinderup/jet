// Runs the conformance suite against the generated C++ runtime.
// Build: see conformance/cpp/CMakeLists.txt, or
//   c++ -std=c++17 -I dist/cpp/include -I <nlohmann include dir> conformance/cpp/run.cpp -o run-cpp
// Usage: run-cpp <cases dir> [filter] [--write-bytecode DIR] [--target full|numeric|minimal]
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
#include <jet/bytecode.hpp>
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
        else if (name == "limit")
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

/** Compares validate() output with the suite's expectation; returns a reason, or "" if it matches. */
static std::string check_problems(const json& suite, const std::vector<jet::Problem>& problems) {
    json got = json::array();
    for (const auto& p : problems) got.push_back(p.to_json());
    const std::string show = got.dump();
    if (suite.contains("problems")) {
        const json& want = suite["problems"];
        if (want.size() != got.size()) return "expected " + std::to_string(want.size()) + " problems, got " + show;
        for (std::size_t i = 0; i < want.size(); ++i) {
            for (const char* key : {"code", "path", "line", "column", "hint"}) {
                const json a = want[i].contains(key) ? want[i][key] : json();
                const json b = got[i].contains(key) ? got[i][key] : json();
                if (a != b) return "problem " + std::to_string(i) + ": expected " + key + " " + a.dump() + ", got " + show;
            }
            if (want[i].contains("message") &&
                got[i]["message"].get<std::string>().find(want[i]["message"].get<std::string>()) == std::string::npos)
                return "problem " + std::to_string(i) + ": expected message containing " + want[i]["message"].dump() + ", got " + show;
        }
        return "";
    }
    if (suite.contains("compile_error")) {
        const std::string needle = suite["compile_error"].get<std::string>();
        for (const auto& p : problems)
            if ((p.path + ": " + p.message).find(needle) != std::string::npos) return "";
        return "expected a problem containing '" + needle + "', got " + show;
    }
    return problems.empty() ? "" : "expected no problems, got " + show;
}

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    auto flag = [&](const std::string& name) {
        auto it = std::find(args.begin(), args.end(), name);
        if (it == args.end() || it + 1 == args.end()) return std::string();
        std::string value = *(it + 1);
        args.erase(it, it + 2);
        return value;
    };
    const std::string write_dir = flag("--write-bytecode");
    const std::string target_name = flag("--target");
    jet::Target target = jet::targets::full;
    if (target_name == "numeric") target = jet::targets::numeric;
    else if (target_name == "minimal") target = jet::targets::minimal;
    else if (!target_name.empty() && target_name != "full") {
        std::cerr << "--target: expected full, numeric or minimal, got " << target_name << "\n";
        return 2;
    }
    if (args.empty()) {
        std::cerr << "usage: run-cpp <cases dir> [filter] [--write-bytecode DIR] [--target PRESET]\n";
        return 2;
    }
    if (!write_dir.empty()) fs::create_directories(write_dir);
    int compiled = 0, not_compiled = 0;
    const std::string filter = args.size() > 1 ? args[1] : "";
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(args[0]))
        if (e.path().extension() == ".json" && e.path().filename().string().find(filter) != std::string::npos)
            files.push_back(e.path());
    std::sort(files.begin(), files.end());

    int passed = 0;
    std::vector<std::string> failures;
    for (const auto& path : files) {
        const std::string file = path.filename().string();
        std::ifstream in(path);
        const json suite = json::parse(in);
        const jet::Functions functions = test_functions(suite.value("functions", json::array()));

        // validate() must agree with loading: no problems for a good program, the listed ones otherwise.
        std::vector<jet::Problem> problems = suite.contains("source")
            ? jet::validate_text(suite["source"].get<std::string>(), functions)
            : jet::validate(suite["program"], functions);
        if (std::string why = check_problems(suite, problems); !why.empty()) {
            failures.push_back(file + ": validate: " + why);
            continue;
        }
        if (suite.contains("problems")) {
            ++passed;
            continue;
        }

        std::optional<jet::Program> program;
        try {
            program.emplace(suite["program"], functions);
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
        if (!write_dir.empty()) {
            // The program's text in declaration order, as the other runtimes' runners write it.
            std::ifstream again(path);
            const std::string text = nlohmann::ordered_json::parse(again)["program"].dump();
            try {
                const std::vector<std::uint8_t> bytes = jet::to_bytecode(text, functions, target);
                std::ofstream(fs::path(write_dir) / (path.stem().string() + ".jetb"), std::ios::binary)
                    .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                ++compiled;
            } catch (const jet::Error& e) {
                if (e.problem.code == "unsupported") ++not_compiled;
                else failures.push_back(file + ": to_bytecode: " + e.problem.code + ": " + e.what());
            }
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
    if (!write_dir.empty())
        std::cout << "bytecode: " << compiled << " programs compiled to " << write_dir << ", " << not_compiled << " not supported by micro-jet\n";
    return failures.empty() ? 0 : 1;
}
