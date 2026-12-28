// Runs the conformance suite against the generated C++ runtime.
// Build: see conformance/cpp/CMakeLists.txt, or
//   c++ -std=c++17 -I dist/cpp/include conformance/cpp/run.cpp -o run-cpp
// Usage: run-cpp <cases dir> [filter] [--write-bytecode DIR] [--target full|numeric|minimal]
//        run-cpp <cases dir> [filter] --threads N [--seconds S]
// --write-bytecode DIR also compiles every program that runs cases to micro-jet bytecode, as
// DIR/<suite>.jetb, for micro-jet's runner to load (conformance/c-micro: --bytecode-dir DIR).
// --threads N runs the cases from N threads at once, for S seconds: see "Threads" in conformance/README.md.
#include <jet/bytecode.hpp>
#include <jet/jet.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <regex>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <locale>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using json = jet::Json;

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
static std::string check_names(const jet::Program& program, const json& rules) {
    std::vector<std::string> inputs;
    if (rules.contains("inputs"))
        for (const auto& item : rules["inputs"].items()) inputs.push_back(item.key);
    if (program.input_names() != inputs) return "expected the input names " + json(inputs).dump() + ", got " + json(program.input_names()).dump();
    const json outputs = rules["outputs"];
    return json(program.output_names()) == outputs ? "" : "expected the output names " + outputs.dump() + ", got " + json(program.output_names()).dump();
}

/** Every host function a suite's program calls. */
static jet::Functions suite_functions(const json& suite) {
    jet::Functions functions = test_functions(suite.contains("functions") ? suite["functions"] : json::array());
    const json fixed = suite.contains("fixed_functions") ? suite["fixed_functions"] : json::object();
    for (const auto& [name, f] : fixed.items())
        functions.add(name, f["sig"].get<std::string>(), [returns = f["returns"]](const json&) { return returns; });
    return functions;
}

/** A suite's program as text. "source" is raw text, for invalid JSON; otherwise it's in declaration order. */
static std::string suite_text(const json& suite) {
    return suite.contains("source") ? suite["source"].get<std::string>() : suite["program"].dump();
}

/** Each case runs twice, with inputs as values and as JSON text; "inputs_text" has only the text. */
static std::vector<std::pair<const json*, bool>> suite_runs(const json& suite) {
    std::vector<std::pair<const json*, bool>> runs;
    for (const auto& c : suite["cases"]) {
        if (!c.contains("inputs_text")) runs.emplace_back(&c, false);
        runs.emplace_back(&c, true);
    }
    return runs;
}

/** Runs one case; returns what is wrong, or "" if it gave the expected result. */
static std::string check_case(const jet::Program& program, const json& c, bool as_text) {
    const bool expect_error = c.contains("error") && c["error"] == true;
    json out;
    try {
        if (!as_text) out = program.evaluate(c["inputs"]);
        else out = json::parse(program.evaluate_text(c.contains("inputs_text") ? c["inputs_text"].get<std::string>() : c["inputs"].dump()));
    } catch (const jet::RuntimeError& e) {
        return expect_error ? "" : std::string("threw: ") + e.what();
    } catch (const std::exception& e) {
        return std::string("threw unexpected exception: ") + e.what();
    }
    if (expect_error) return "expected an error, got " + out.dump();
    return out == c["outputs"] ? "" : "expected " + c["outputs"].dump() + ", got " + out.dump();
}

/**
 * --threads: every thread loads every program and runs every case, on programs that all threads share.
 * A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
 */
static int run_threads(const std::vector<fs::path>& files, int threads, double seconds) {
    struct Suite {
        std::string file;
        json suite;
        jet::Functions functions;
        std::string text;
        std::vector<std::pair<const json*, bool>> runs;
        std::mutex mutex;
        std::shared_ptr<const jet::Program> program;
    };
    std::vector<std::unique_ptr<Suite>> suites;
    for (const auto& path : files) {
        auto s = std::make_unique<Suite>();
        std::ifstream in(path, std::ios::binary);
        s->file = path.filename().string();
        s->suite = json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
        s->functions = suite_functions(s->suite);
        s->text = suite_text(s->suite);
        if (s->suite.contains("cases")) s->runs = suite_runs(s->suite);
        suites.push_back(std::move(s));
    }

    std::mutex mutex;
    std::vector<std::string> failures;
    std::atomic<bool> go{false}, stop{false};
    std::atomic<long> loads{0}, evaluations{0};
    const auto check = [&](const Suite& s, const std::string& why) {
        if (why.empty()) return;
        const std::lock_guard<std::mutex> lock(mutex);
        failures.push_back(s.file + ": " + why);
        if (failures.size() >= 20) stop = true;
    };
    const auto load = [&](Suite& s) {
        const std::vector<jet::Problem> problems = jet::validate_text(s.text, s.functions);
        check(s, check_problems(s.suite, problems));
        try {
            auto program = std::make_shared<const jet::Program>(jet::Program::parse(s.text, s.functions));
            const std::lock_guard<std::mutex> lock(s.mutex);
            s.program.swap(program);
        } catch (const jet::Error& e) {
            check(s, check_error(e, problems));
        }
        try {
            jet::to_bytecode(s.text, s.functions, jet::Target::full);
        } catch (const jet::Error& e) {
            if (problems.empty() && e.problem.code != "unsupported") check(s, std::string("to_bytecode: ") + e.what());
        }
        ++loads;
    };
    const auto evaluate = [&](Suite& s) {
        std::shared_ptr<const jet::Program> program;
        {
            const std::lock_guard<std::mutex> lock(s.mutex);
            program = s.program;
        }
        if (!program) return;
        for (const auto& [c, as_text] : s.runs) check(s, check_case(*program, *c, as_text));
        evaluations += static_cast<long>(s.runs.size());
    };
    // std::regex, in the host function matches, has a race of its own in libstdc++: it caches every character
    // it narrows or widens, without a lock (GCC bug 77704). Fill that cache first; it isn't what we test.
    const auto& ctype = std::use_facet<std::ctype<char>>(std::locale());
    for (int c = 1; c < 256; ++c) ctype.narrow(ctype.widen(static_cast<char>(c)), '\0');

    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i)
        pool.emplace_back([&, i] {
            while (!go) std::this_thread::yield();
            // Together and in the same order, so that the first use of everything happens on many threads.
            for (auto& s : suites) {
                if (stop) return;
                load(*s);
                evaluate(*s);
            }
            for (std::size_t n = static_cast<std::size_t>(i); !stop; ++n) {
                Suite& s = *suites[n % suites.size()];
                if (n % 50 == 0) load(s);
                evaluate(s);
            }
        });
    go = true;
    // The time starts when every program was loaded once by every thread, however slow a sanitizer makes that.
    const long all = static_cast<long>(suites.size()) * threads;
    while (!stop && loads < all) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (!stop && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    stop = true;
    for (auto& t : pool) t.join();

    for (const auto& f : failures) std::cout << "FAIL " << f << "\n";
    std::cout << "cpp: " << threads << " threads, " << loads << " loads, " << evaluations << " evaluations, " << failures.size() << " failed\n";
    return failures.empty() ? 0 : 1;
}

/** "work" in a case: evaluating passes with that as its limit, and not with one less. */
static std::string check_work(const json& c, const std::string& text, const jet::Functions& functions) {
    if (!c.contains("work")) return "";
    const auto work = c["work"].get<std::uint64_t>();
    const auto error = [&](std::uint64_t limit) -> std::string {
        try {
            jet::Program::parse(text, functions, limit).evaluate(c["inputs"]);
            return "";
        } catch (const jet::RuntimeError& e) {
            return e.what();
        }
    };
    const std::string at = error(work);
    if (!at.empty()) return "with " + std::to_string(work) + " as its limit: " + at;
    if (work == 0) return "";
    const std::string limit = std::to_string(work - 1), below = error(work - 1);
    if (below.find("more work than its limit of " + limit) != std::string::npos) return "";
    return "with " + limit + " as its limit: " + (below.empty() ? "passes too" : below);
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
    const std::string threads = flag("--threads"), seconds = flag("--seconds");
    jet::Target target = jet::Target::full;
    if (target_name == "numeric") target = jet::Target::numeric;
    else if (target_name == "minimal") target = jet::Target::minimal;
    else if (!target_name.empty() && target_name != "full") {
        std::cerr << "--target: expected full, numeric or minimal, got " << target_name << "\n";
        return 2;
    }
    if (args.empty()) {
        std::cerr << "usage: run-cpp <cases dir> [filter] [--write-bytecode DIR] [--target PRESET] [--threads N [--seconds S]]\n";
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
    if (!threads.empty()) {
        // work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
        files.erase(std::remove_if(files.begin(), files.end(), [](const fs::path& p) { return p.filename().string().rfind("work-limit-", 0) == 0; }), files.end());
        return run_threads(files, std::stoi(threads), seconds.empty() ? 10 : std::stod(seconds));
    }

    int passed = 0;
    std::vector<std::string> failures;
    for (const auto& path : files) {
        const std::string file = path.filename().string();
        std::ifstream in(path, std::ios::binary);
        const json suite = json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
        const std::string text = suite_text(suite);
        const auto list = [&](const char* key) { return suite.contains(key) ? suite[key] : json::array(); };
        const jet::Functions functions = suite_functions(suite);
        const json bad_functions = list("bad_functions");
        for (const auto& f : bad_functions) {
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
        why = check_names(*program, suite["program"]);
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
        for (const auto& [c, as_text] : suite_runs(suite)) {
            std::string problem = check_case(*program, *c, as_text);
            if (problem.empty() && !as_text) problem = check_work(*c, text, functions);
            if (problem.empty()) ++passed;
            else failures.push_back(file + " [" + (*c)["name"].get<std::string>() + "] (" + (as_text ? "text" : "values") + "): " + problem);
        }
    }
    for (const auto& f : failures) std::cout << "FAIL " << f << "\n";
    std::cout << "cpp: " << passed << " passed, " << failures.size() << " failed\n";
    if (!write_dir.empty())
        std::cout << "bytecode: " << compiled << " programs compiled to " << write_dir << ", " << not_compiled << " not supported by micro-jet\n";
    return failures.empty() ? 0 : 1;
}
