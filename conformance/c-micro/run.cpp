// Runs the conformance suite against micro-jet (dist/c-micro/microjet.h).
// Build: see conformance/c-micro/CMakeLists.txt.
// Usage: run-c-micro <cases dir> [filter] [--verbose] [--alloc] [--bytecode] [--write-bytecode dir] [--bytecode-dir dir]
//        run-c-micro <cases dir> [filter] --threads N [--seconds S]
//
// --bytecode compiles every rule that loads (microjet_compile), loads the bytecode into another
// buffer and runs the cases on that, so bytecode must give the same results as the JSON rule.
// --write-bytecode DIR does the same and keeps each rule's bytecode in DIR, and --bytecode-dir DIR
// runs the cases on those files only, the way a device that loads only bytecode would.
//
// --threads N runs the cases from N threads at once, for S seconds: see "Threads" in conformance/README.md.
//
// micro-jet supports a subset of Jet (spec/micro.json). A case whose program needs more must fail
// to load with the code "unsupported"; it is counted, not failed. Every other case must give the
// same result as in the other runtimes. The test host functions are those of conformance/README.md;
// fetch and count_keys use json, which micro-jet doesn't have, so suites calling them are unsupported.
//
// micro-jet stops at the first problem, so where a suite lists the problems validate() finds,
// micro-jet's problem must be one of them.
#include <microjet.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <locale>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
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

// ---------------------------------------------------------------- test host functions

static int reply(const json& result, char* out, std::size_t size) {
    const std::string text = result.dump();
    if (text.size() + 1 > size) {
        std::snprintf(out, size, "result too large");
        return 1;
    }
    std::memcpy(out, text.c_str(), text.size() + 1);
    return 0;
}

static int fn_matches(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(args, args + n);
    return reply(std::regex_search(a[0].get<std::string>(), std::regex(a[1].get<std::string>(), std::regex::ECMAScript)), out, size);
}
static int fn_limit(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(args, args + n);
    return reply(std::min(std::max(a[0].get<double>(), a[1].get<double>()), a[2].get<double>()), out, size);
}
static int fn_total_qty(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(args, args + n);
    std::int64_t total = 0;
    for (const auto& item : a[0]) total += item["qty"].get<std::int64_t>();
    return reply(total, out, size);
}
static int fn_point(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(args, args + n);
    return reply({{"x", a[0]}, {"y", a[1]}}, out, size);
}
static int fn_bad_result(void*, const char*, std::size_t, char* out, std::size_t size) { return reply("oops", out, size); }
static int fn_boom(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "boom");
    return 1;
}
/* user: the json it returns */
static int fn_fixed(void* user, const char*, std::size_t, char* out, std::size_t size) { return reply(*static_cast<const json*>(user), out, size); }
static int fn_unused(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "not available in this runner");
    return 1;
}

static const std::map<std::string, microjet_function>& test_functions() {
    static const std::map<std::string, microjet_function> fns = {
        {"matches", {"matches", "string, string -> bool", fn_matches, nullptr}},
        {"limit", {"limit", "double, double, double -> double", fn_limit, nullptr}},
        {"total_qty", {"total_qty", "list<Item> -> int", fn_total_qty, nullptr}},
        {"point", {"point", "int, int -> Point", fn_point, nullptr}},
        {"bad_result", {"bad_result", "int -> int", fn_bad_result, nullptr}},
        {"boom", {"boom", "int -> int", fn_boom, nullptr}},
        {"fetch", {"fetch", "string -> json", fn_unused, nullptr}},
        {"count_keys", {"count_keys", "json -> int", fn_unused, nullptr}},
    };
    return fns;
}

static json problem_json(const microjet_problem& p) {
    json j = {{"code", p.code}, {"message", p.message}, {"path", p.path}};
    if (p.line > 0) {
        j["line"] = p.line;
        j["column"] = p.column;
    }
    if (p.hint[0]) j["hint"] = p.hint;
    return j;
}

/** Does micro-jet's one problem match what the suite expects? Returns a reason, or "" if it does. */
[[maybe_unused]] static std::string check_problem(const json& suite, const microjet_problem* problem) {
    const std::string show = problem ? problem_json(*problem).dump() : "no problem";
    if (suite.contains("problems") && !suite["problems"].empty()) {
        if (!problem) return "expected one of " + suite["problems"].dump() + ", got no problem";
        const json got = problem_json(*problem);
        for (const auto& want : suite["problems"]) {
            bool ok = true;
            for (const char* key : {"code", "path", "line", "column", "hint"}) {
                const json a = want.contains(key) ? want[key] : json();
                const json b = got.contains(key) ? got[key] : json();
                ok = ok && a == b;
            }
            if (want.contains("message"))
                ok = ok && got["message"].get<std::string>().find(want["message"].get<std::string>()) != std::string::npos;
            if (ok) return "";
        }
        return "expected one of " + suite["problems"].dump() + ", got " + show;
    }
    if (suite.contains("compile_error")) {
        if (!problem) return "expected a load error containing '" + suite["compile_error"].get<std::string>() + "'";
        char located[512];
        microjet_problem_format(problem, located, sizeof located);
        const std::string needle = suite["compile_error"].get<std::string>();
        const std::string short_form = std::string(problem->path) + ": " + problem->message;
        if (std::string(located).find(needle) != std::string::npos || short_form.find(needle) != std::string::npos) return "";
        return "expected a problem containing '" + needle + "', got " + show;
    }
    return problem ? "expected no problems, got " + show : "";
}

#if MICROJET_LOAD_JSON
/** micro-jet reports one problem per load, so each step with a problem also loads without the other ones. */
static std::string check_each_step(const json& suite, const std::vector<microjet_function>& functions, void* buf, std::size_t size) {
    const json problems = suite.value("problems", json::array());
    if (problems.size() < 2) return "";
    std::vector<std::string> bad;
    for (const auto& p : problems) {
        const std::string path = p["path"].get<std::string>();
        if (path.rfind("steps.", 0) != 0) return "";
        bad.push_back(path.substr(6));
    }
    for (std::size_t i = 0; i < bad.size(); ++i) {
        json one = {{"problems", {problems[i]}}, {"program", suite["program"]}};
        for (const auto& name : bad)
            if (name != bad[i]) one["program"]["steps"][name] = "0";
        const std::string text = one["program"].dump();
        microjet_program program{};
        microjet_problem problem{};
        const microjet_status s = microjet_load_json_with(&program, text.data(), text.size(), functions.data(),
                                                          static_cast<int>(functions.size()), buf, size, &problem);
        if (s == MICROJET_ERR_LOAD && std::string(problem.code) == "unsupported") continue;
        if (std::string why = check_problem(one, s == MICROJET_OK ? nullptr : &problem); !why.empty()) return why;
    }
    return "";
}
#endif

#if MICROJET_ALLOCATOR
// --alloc: programs and runs take their memory from this allocator instead of a buffer, and
// everything taken must be given back.
struct Counting {
    std::size_t live = 0, blocks = 0, peak = 0;
    std::map<void*, std::size_t> sizes;
};
static Counting counting;
static void* counting_alloc(void* user, std::size_t size) {
    auto* c = static_cast<Counting*>(user);
    void* p = std::malloc(size);
    if (!p) return nullptr;
    c->sizes[p] = size;
    c->live += size;
    ++c->blocks;
    c->peak = std::max(c->peak, c->live);
    return p;
}
static void counting_free(void* user, void* p) {
    auto* c = static_cast<Counting*>(user);
    auto it = c->sizes.find(p);
    if (it == c->sizes.end()) {
        std::cerr << "free of a block that was never allocated\n";
        std::abort();
    }
    c->live -= it->second;
    --c->blocks;
    c->sizes.erase(it);
    std::free(p);
}
#endif

/**
 * Evaluates one case in a run that microjet_begin... started with the status `s`; returns what is wrong, or "".
 * `may_fill`: lists and strings that double may fill a fixed buffer before they reach the work limit.
 */
static std::string check_case(microjet_run* run, microjet_status s, const json& c, bool may_fill = false) {
    const bool expect_error = c.value("error", false);
    const std::string inputs = c.contains("inputs_text") ? c["inputs_text"].get<std::string>() : c["inputs"].dump();
    if (s == MICROJET_OK) s = microjet_set_inputs_json(run, inputs.data(), inputs.size());
    if (s == MICROJET_OK) s = microjet_eval(run);
    if (s == MICROJET_ERR_NO_MEMORY && !(may_fill && expect_error)) return microjet_status_name(s);
    if (s != MICROJET_OK) return expect_error ? "" : std::string(microjet_status_name(s)) + ": " + microjet_run_error(run);
    static thread_local char out[1 << 16];
    std::size_t len = 0;
    if (microjet_get_outputs_json(run, out, sizeof out, &len) != MICROJET_OK) return "outputs don't fit";
    const json got = json::parse(std::string(out, len));
    if (expect_error) return "expected an error, got " + got.dump();
    return same(got, c["outputs"]) ? "" : "expected " + c["outputs"].dump() + ", got " + got.dump();
}

/** The host functions a suite's program calls. They point into `fixed`, a copy of the suite's fixed_functions. */
static std::vector<microjet_function> suite_functions(const json& suite, json& fixed) {
    std::vector<microjet_function> functions;
    for (const auto& name : suite.value("functions", json::array())) functions.push_back(test_functions().at(name.get<std::string>()));
    fixed = suite.value("fixed_functions", json::object());
    for (auto& [name, f] : fixed.items())
        functions.push_back({name.c_str(), f["sig"].get_ref<const std::string&>().c_str(), fn_fixed, &f["returns"]});
    return functions;
}

#if MICROJET_LOAD_JSON && MICROJET_ALLOCATOR && MICROJET_BYTECODE
static void* heap_alloc(void*, std::size_t size) { return std::malloc(size); }
static void heap_free(void*, void* p) { std::free(p); }

/**
 * --threads: every thread loads every program and runs every case, on programs that all threads share.
 * A thread that loads a program puts it in the place of the shared one, which others may be evaluating.
 * Programs come from JSON or bytecode, and live in a buffer or on the heap; so do the runs.
 */
static int run_threads(const std::vector<fs::path>& files, int threads, double seconds) {
    static const microjet_allocator heap{heap_alloc, heap_free, nullptr, 0};
    struct Loaded {
        std::vector<unsigned char> buf;
        microjet_program program{};
        Loaded() = default;
        Loaded(const Loaded&) = delete;
        Loaded& operator=(const Loaded&) = delete;
        ~Loaded() { microjet_program_free(&program); }
    };
    struct Suite {
        std::string file, text;
        json suite, fixed;
        std::vector<microjet_function> functions;
        std::mutex mutex;
        std::shared_ptr<const Loaded> program;
    };
    constexpr std::size_t size = 1 << 18;
    std::vector<std::unique_ptr<Suite>> suites;
    for (const auto& path : files) {
        auto s = std::make_unique<Suite>();
        std::ifstream in(path);
        s->file = path.filename().string();
        s->suite = json::parse(in);
        s->functions = suite_functions(s->suite, s->fixed);
        s->text = s->suite.contains("source") ? s->suite["source"].get<std::string>() : s->suite["program"].dump();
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
    const auto load = [&](Suite& s, int how) {
        auto loaded = std::make_shared<Loaded>();
        microjet_problem problem{};
        const int n = static_cast<int>(s.functions.size());
        microjet_status status;
        if (how % 3 == 0) {
            status = microjet_load_json_alloc(&loaded->program, s.text.data(), s.text.size(), s.functions.data(), n, &heap, &problem);
        } else if (how % 3 == 1) {
            loaded->buf.resize(size);
            status = microjet_load_json_with(&loaded->program, s.text.data(), s.text.size(), s.functions.data(), n, loaded->buf.data(), size, &problem);
        } else {
            std::vector<unsigned char> code(1 << 16), scratch(size);
            std::size_t len = 0;
            loaded->buf.resize(size);
            status = microjet_compile_with(s.text.data(), s.text.size(), s.functions.data(), n, code.data(), code.size(), &len, scratch.data(), size, &problem);
            if (status == MICROJET_OK)
                status = microjet_load_bytecode_with(&loaded->program, code.data(), len, s.functions.data(), n, loaded->buf.data(), size, &problem);
        }
        ++loads;
        if (status == MICROJET_ERR_LOAD && std::string(problem.code) == "unsupported") return;
        if (status != MICROJET_OK && status != MICROJET_ERR_LOAD) return check(s, std::string("load: ") + microjet_status_name(status));
        check(s, check_problem(s.suite, status == MICROJET_OK ? nullptr : &problem));
        if (status != MICROJET_OK) return;
        std::shared_ptr<const Loaded> shared = std::move(loaded);
        const std::lock_guard<std::mutex> lock(s.mutex);
        s.program.swap(shared);
    };
    const auto evaluate = [&](Suite& s, int how, std::vector<unsigned char>& arena) {
        std::shared_ptr<const Loaded> shared;
        {
            const std::lock_guard<std::mutex> lock(s.mutex);
            shared = s.program;
        }
        if (!shared || !s.suite.contains("cases")) return;
        for (const auto& c : s.suite["cases"]) {
            microjet_run run;
            const microjet_status status = how % 2 ? microjet_begin_in(&run, &shared->program, arena.data(), arena.size())
                                                   : microjet_begin_alloc(&run, &shared->program, &heap);
            check(s, check_case(&run, status, c));
            microjet_end(&run);
            ++evaluations;
        }
    };
    // std::regex, in the host function matches, has a race of its own in libstdc++: it caches every character
    // it narrows or widens, without a lock (GCC bug 77704). Fill that cache first; it isn't what we test.
    const auto& ctype = std::use_facet<std::ctype<char>>(std::locale());
    for (int c = 1; c < 256; ++c) ctype.narrow(ctype.widen(static_cast<char>(c)), '\0');

    std::vector<std::thread> pool;
    for (int i = 0; i < threads; ++i)
        pool.emplace_back([&, i] {
            std::vector<unsigned char> arena(size);
            while (!go) std::this_thread::yield();
            // Together and in the same order, so that the first use of everything happens on many threads.
            for (auto& s : suites) {
                if (stop) return;
                load(*s, i);
                evaluate(*s, i, arena);
            }
            for (int n = i; !stop; ++n) {
                Suite& s = *suites[static_cast<std::size_t>(n) % suites.size()];
                if (n % 50 == 0) load(s, n / 50);
                evaluate(s, n, arena);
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
    std::cout << "c-micro: " << threads << " threads, " << loads << " loads, " << evaluations << " evaluations, " << failures.size() << " failed\n";
    return failures.empty() ? 0 : 1;
}
#endif

/** "work" in a case: evaluating passes with that as its limit, and not with one less. */
static std::string check_work(const json& c, microjet_program program) {
    if (!c.contains("work")) return "";
    const std::string inputs = c["inputs"].dump();
    const auto work = c["work"].get<std::uint32_t>();
    const auto status = [&](std::uint32_t limit, std::string& error) {
        program.max_work = limit;
        microjet_run run;
        microjet_status s = microjet_begin(&run, &program);
        if (s == MICROJET_OK) s = microjet_set_inputs_json(&run, inputs.data(), inputs.size());
        if (s == MICROJET_OK) s = microjet_eval(&run);
        error = std::string(microjet_status_name(s)) + ": " + microjet_run_error(&run);
        microjet_end(&run);
        return s;
    };
    std::string error;
    if (status(work, error) != MICROJET_OK) return "with " + std::to_string(work) + " as its limit: " + error;
    if (work == 0) return "";
    const std::string limit = std::to_string(work - 1);
    if (status(work - 1, error) == MICROJET_ERR_RUNTIME &&
        (!MICROJET_ERROR_STRINGS || error.find("more work than its limit of " + limit) != std::string::npos))
        return "";
    return "with " + limit + " as its limit: " + error;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: run-c-micro <cases dir> [filter] [--verbose] [--alloc] [--bytecode] [--write-bytecode dir] [--bytecode-dir dir] [--threads N [--seconds S]]\n";
        return 2;
    }
    std::string filter;
    std::string write_dir, bytecode_dir;
    int threads = 0;
    double seconds = 10;
    bool verbose = false, use_alloc = false, use_bytecode = false;
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--verbose") verbose = true;
        else if (arg == "--alloc") use_alloc = true;
        else if (arg == "--bytecode") use_bytecode = true;
        else if (arg == "--write-bytecode" && i + 1 < argc) use_bytecode = true, write_dir = argv[++i];
        else if (arg == "--bytecode-dir" && i + 1 < argc) bytecode_dir = argv[++i];
        else if (arg == "--threads" && i + 1 < argc) threads = std::stoi(argv[++i]);
        else if (arg == "--seconds" && i + 1 < argc) seconds = std::stod(argv[++i]);
        else filter = arg;
    }
#if !MICROJET_LOAD_JSON
    if (bytecode_dir.empty()) {
        std::cerr << "this build loads only bytecode (MICROJET_LOAD_JSON=0): pass --bytecode-dir\n";
        return 2;
    }
#endif
    (void)use_bytecode;
    if (!write_dir.empty()) fs::create_directories(write_dir);
#if MICROJET_ALLOCATOR
    const microjet_allocator allocator{counting_alloc, counting_free, &counting, 0};
#else
    if (use_alloc) {
        std::cerr << "this build has no allocator support (MICROJET_ALLOCATOR=0)\n";
        return 2;
    }
#endif
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(argv[1]))
        if (e.path().extension() == ".json" && e.path().filename().string().find(filter) != std::string::npos)
            files.push_back(e.path());
    std::sort(files.begin(), files.end());
    if (threads > 0) {
#if MICROJET_LOAD_JSON && MICROJET_ALLOCATOR && MICROJET_BYTECODE
        // work-limit-*.json do as much work as the default limit allows: too much memory for many threads.
        files.erase(std::remove_if(files.begin(), files.end(), [](const fs::path& p) { return p.filename().string().rfind("work-limit-", 0) == 0; }), files.end());
        return run_threads(files, threads, seconds);
#else
        (void)seconds;
        std::cerr << "--threads needs a build with the JSON loader, allocators and bytecode\n";
        return 2;
#endif
    }

    // Generous buffers: the suite checks behaviour, not how small the buffers can be.
    static unsigned char buf[1 << 18];
    int passed = 0, suites = 0;
    std::vector<std::string> failures, unsupported;
    for (const auto& path : files) {
        const std::string file = path.filename().string();
        std::ifstream in(path);
        const json suite = json::parse(in);
        ++suites;
        json fixed;
        const std::vector<microjet_function> functions = suite_functions(suite, fixed);
        const std::string text = suite.contains("source") ? suite["source"].get<std::string>() : suite["program"].dump();

        microjet_program program{};
        microjet_problem problem{};
        struct ProgramEnd {
            microjet_program* p;
            ~ProgramEnd() { microjet_program_free(p); }
        } program_end{&program};
#if MICROJET_LOAD_JSON && MICROJET_HOST_FUNCTIONS
        for (const auto& f : suite.value("bad_functions", json::array())) {
            const std::string name = f["name"].get<std::string>(), sig = f["sig"].get<std::string>();
            const std::string want = "function '" + name + "': " + f["error"].get<std::string>();
            const microjet_function bad{name.c_str(), sig.c_str(), fn_unused, nullptr};
            const microjet_status s = microjet_load_json_with(&program, text.data(), text.size(), &bad, 1, buf, sizeof buf, &problem);
            if (s == MICROJET_ERR_LOAD && std::string(problem.code) == "invalid_function" && std::string(problem.message).find(want) != std::string::npos) ++passed;
            else failures.push_back(file + ": expected invalid_function, " + want + ", got " + microjet_status_name(s) + ", " + problem.message);
        }
        program = microjet_program{};
        problem = microjet_problem{};
#endif
        if (!bytecode_dir.empty()) {
#if MICROJET_BYTECODE
            // As on a device: only the bytecode another build compiled, nothing parsed here.
            if (!suite.contains("cases")) continue;
            std::ifstream bin(fs::path(bytecode_dir) / (path.stem().string() + ".jetb"), std::ios::binary);
            if (!bin) {
                unsupported.push_back(file + ": not compiled");
                continue;
            }
            const std::string code((std::istreambuf_iterator<char>(bin)), std::istreambuf_iterator<char>());
            const microjet_status s = microjet_load_bytecode_with(&program, code.data(), code.size(), functions.data(),
                                                                  static_cast<int>(functions.size()), buf, sizeof buf, &problem);
            if (s == MICROJET_ERR_LOAD && std::string(problem.code) == "unsupported") {
                unsupported.push_back(file + ": bytecode: " + problem.message);
                continue;
            }
            if (s != MICROJET_OK) {
                failures.push_back(file + ": bytecode: " + microjet_status_name(s) + ": " + problem.code + ": " + problem.message);
                continue;
            }
#else
            std::cerr << "this build has no bytecode support (MICROJET_BYTECODE=0)\n";
            return 2;
#endif
        } else {
#if MICROJET_LOAD_JSON
#if MICROJET_ALLOCATOR
            const microjet_status loaded =
                use_alloc ? microjet_load_json_alloc(&program, text.data(), text.size(), functions.data(), static_cast<int>(functions.size()),
                                                     &allocator, &problem)
                          : microjet_load_json_with(&program, text.data(), text.size(), functions.data(), static_cast<int>(functions.size()), buf,
                                                    sizeof buf, &problem);
#else
            const microjet_status loaded = microjet_load_json_with(&program, text.data(), text.size(), functions.data(),
                                                                   static_cast<int>(functions.size()), buf, sizeof buf, &problem);
#endif
            if (loaded == MICROJET_ERR_LOAD && std::string(problem.code) == "unsupported") {
                unsupported.push_back(file + ": " + problem.path + ": " + problem.message);
                continue;
            }
            if (loaded != MICROJET_OK && loaded != MICROJET_ERR_LOAD) {
                failures.push_back(file + ": load: " + microjet_status_name(loaded) + " (" + problem.path + ")");
                continue;
            }
            if (std::string why = check_problem(suite, loaded == MICROJET_OK ? nullptr : &problem); !why.empty()) {
                failures.push_back(file + ": load: " + why);
                continue;
            }
            if (std::string why = check_each_step(suite, functions, buf, sizeof buf); !why.empty()) {
                failures.push_back(file + ": load: " + why);
                continue;
            }
            if (loaded != MICROJET_OK || !suite.contains("cases")) {
                ++passed;
                continue;
            }
#endif
        }
        const microjet_program* evaluated = &program;
#if MICROJET_BYTECODE && MICROJET_LOAD_JSON
        microjet_program from_bytecode;
        if (use_bytecode) {
            static unsigned char scratch[1 << 18], code[1 << 16], loaded_from[1 << 18];
            const int n = static_cast<int>(functions.size());
            std::size_t len = 0;
            microjet_status s =
                microjet_compile_with(text.data(), text.size(), functions.data(), n, code, sizeof code, &len, scratch, sizeof scratch, &problem);
            if (s == MICROJET_OK)
                s = microjet_load_bytecode_with(&from_bytecode, code, len, functions.data(), n, loaded_from, sizeof loaded_from, &problem);
            if (s != MICROJET_OK) {
                failures.push_back(file + ": bytecode: " + microjet_status_name(s) + ": " + problem.code + ": " + problem.message);
                continue;
            }
            if (!write_dir.empty()) {
                std::ofstream out(fs::path(write_dir) / (path.stem().string() + ".jetb"), std::ios::binary);
                out.write(reinterpret_cast<const char*>(code), static_cast<std::streamsize>(len));
            }
            evaluated = &from_bytecode;
        }
#endif
        for (const auto& c : suite["cases"]) {
            const std::string where = file + " [" + c["name"].get<std::string>() + "]";
            microjet_run run;
            const microjet_status s = microjet_begin(&run, evaluated);
            struct RunEnd {
                microjet_run* r;
                ~RunEnd() { microjet_end(r); }
            } run_end{&run};
            std::string why = check_case(&run, s, c, !use_alloc && file.rfind("work-limit-", 0) == 0);
            if (why.empty()) why = check_work(c, *evaluated);
            if (why.empty()) ++passed;
            else failures.push_back(where + ": " + why);
        }
    }
#if MICROJET_ALLOCATOR
    if (use_alloc && (counting.live || counting.blocks))
        failures.push_back("the allocator still lends " + std::to_string(counting.live) + " bytes in " + std::to_string(counting.blocks) + " blocks");
    else if (use_alloc) std::cout << "allocator: everything given back, peak " << counting.peak << " bytes\n";
#endif
    for (const auto& f : failures) std::cout << "FAIL " << f << "\n";
    if (verbose)
        for (const auto& u : unsupported) std::cout << "unsupported " << u << "\n";
    std::cout << "c-micro: " << passed << " passed, " << failures.size() << " failed, " << unsupported.size() << " of " << suites
              << " suites need features micro-jet doesn't have yet\n";
    return failures.empty() ? 0 : 1;
}
