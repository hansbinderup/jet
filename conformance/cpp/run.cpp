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

/** A jet::Error must carry the same problems as validate(), and be the first of them. */
static std::string check_error(const jet::Error& e, const std::vector<jet::Problem>& problems) {
    if (problems.empty()) return e.what();
    json got = json::array(), want = json::array();
    for (const auto& p : e.problems) got.push_back(p.to_json());
    for (const auto& p : problems) want.push_back(p.to_json());
    if (e.problem.to_json() != want[0]) return "expected the first problem, " + want[0].dump() + ", got " + e.problem.to_json().dump();
    if (std::string(e.what()).find(problems[0].message) == std::string::npos) return "expected '" + problems[0].message + "', got '" + e.what() + "'";
    return got == want ? "" : "expected the problems " + want.dump() + ", got " + got.dump();
}

/** The names a program gives must be the ones it declares, in order. */
static std::string check_names(const jet::Program& program, const nlohmann::ordered_json& rules) {
    std::vector<std::string> inputs;
    if (rules.contains("inputs"))
        for (const auto& item : rules["inputs"].items()) inputs.push_back(item.key());
    if (program.input_names() != inputs) return "expected the input names " + json(inputs).dump() + ", got " + json(program.input_names()).dump();
    const json outputs = rules["outputs"];
    return json(program.output_names()) == outputs ? "" : "expected the output names " + outputs.dump() + ", got " + json(program.output_names()).dump();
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
    jet::Target target = jet::Target::full;
    if (target_name == "numeric") target = jet::Target::numeric;
    else if (target_name == "minimal") target = jet::Target::minimal;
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
        const auto ordered = nlohmann::ordered_json::parse(in);
        const json suite = ordered;
        // "source": raw text, for invalid JSON; otherwise the program's text in declaration order.
        const std::string text = suite.contains("source") ? suite["source"].get<std::string>() : ordered["program"].dump();
        jet::Functions functions = test_functions(suite.value("functions", json::array()));
        const json fixed = suite.value("fixed_functions", json::object());
        for (const auto& [name, f] : fixed.items())
            functions.add(name, f["sig"].get<std::string>(), [returns = f["returns"]](const json&) { return returns; });

        for (const auto& f : suite.value("bad_functions", json::array())) {
            const std::string name = f["name"].get<std::string>(), want = "function '" + name + "': " + f["error"].get<std::string>();
            jet::Functions bad;
            bad.add(name, f["sig"].get<std::string>(), [](const json&) { return json(); });
            try {
                jet::Program::parse(text, bad);
                failures.push_back(file + ": " + want + ": loaded");
            } catch (const jet::Error& e) {
                if (e.problem.code == "invalid_function" && std::string(e.what()).find(want) != std::string::npos) ++passed;
                else failures.push_back(file + ": expected invalid_function, " + want + ", got " + e.problem.code + ", " + e.what());
            }
        }

        // validate() must agree with loading: no problems for a good program, the listed ones otherwise.
        const std::vector<jet::Problem> problems = jet::validate_text(text, functions);
        std::string why = check_problems(suite, problems);
        if (why.empty() && !suite.contains("source")) why = check_problems(suite, jet::validate(suite["program"], functions));
        if (!why.empty()) {
            failures.push_back(file + ": validate: " + why);
            continue;
        }

        // Load from text and, unless the case is about the text, from the parsed program.
        std::optional<jet::Program> program;
        try {
            if (!suite.contains("source")) program.emplace(suite["program"], functions);
            program.emplace(jet::Program::parse(text, functions));
        } catch (const jet::Error& e) {
            why = check_error(e, problems);
            if (why.empty()) ++passed;
            else failures.push_back(file + ": load: " + why);
            continue;
        }
        if (!problems.empty()) {
            failures.push_back(file + ": expected a load error, " + problems[0].message);
            continue;
        }
        why = check_names(*program, ordered["program"]);
        if (!why.empty()) failures.push_back(file + ": " + why);
        if (suite["program"]["jet"] != jet::VERSION) failures.push_back(file + ": VERSION is " + jet::VERSION);
        if (!write_dir.empty()) {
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
        // Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text.
        std::vector<std::pair<const json*, bool>> runs;
        for (const auto& c : suite["cases"]) {
            if (!c.contains("inputs_text")) runs.emplace_back(&c, false);
            runs.emplace_back(&c, true);
        }
        for (const auto& [case_, as_text] : runs) {
            const json& c = *case_;
            const std::string where = file + " [" + c["name"].get<std::string>() + "] (" + (as_text ? "text" : "values") + ")";
            const bool expect_error = c.value("error", false);
            json out;
            try {
                if (!as_text) out = program->evaluate(c["inputs"]);
                else out = program->evaluate_text(c.contains("inputs_text") ? c["inputs_text"].get<std::string>() : c["inputs"].dump());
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
