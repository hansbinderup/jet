// Benchmarks micro-jet (dist/c-micro/microjet.h) on bench/cases.
// Usage: bench-micro <cases dir> [--json out.json] [filter]
//
// Times, as the median of 7 rounds of at least 100 ms each like the Rust, Python and C# harnesses:
//   load      parse and check the program's JSON text into a buffer;
//   bytecode  load the same rule from bytecode compiled ahead of time (microjet_compile);
//   evaluate  evaluate a run whose inputs are already set: micro-jet's form of "inputs that are
//             already parsed", since a run keeps its inputs and evaluates again and again;
//   json      the whole round from text: start a run, set the inputs from JSON text, evaluate and
//             write the outputs as JSON (micro-jet has no JSON document type of its own).
//
// micro-jet never allocates: it works in buffers the app passes in. So instead of counting
// allocations, "peak_bytes" is the smallest buffer that works, found by trying sizes: for load,
// the buffer microjet_load_json needs (the program and its scratch space while loading), and for
// evaluate and json, the arena a run needs (microjet_begin_in) for the inputs, the outputs and the
// lists and strings made on the way. "program_bytes" is what the loaded program keeps.
#include <microjet.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {
// Keeps the compiler from dropping a result.
template <class T>
void keep(T const& v) {
    asm volatile("" : : "g"(&v) : "memory");
}

// Median nanoseconds per call over 7 rounds of at least 100 ms each.
template <class Fn>
double time_ns(Fn&& f) {
    using clock = std::chrono::steady_clock;
    std::uint64_t n = 1;
    for (;;) {
        const auto t = clock::now();
        for (std::uint64_t i = 0; i < n; ++i) f();
        if (clock::now() - t >= std::chrono::milliseconds(100)) break;
        n *= 2;
    }
    std::vector<double> rounds;
    for (int r = 0; r < 7; ++r) {
        const auto t = clock::now();
        for (std::uint64_t i = 0; i < n; ++i) f();
        rounds.push_back(std::chrono::duration<double, std::nano>(clock::now() - t).count() / static_cast<double>(n));
    }
    std::sort(rounds.begin(), rounds.end());
    return rounds[3];
}

// The smallest size for which ok(size) holds (ok is monotonic), or 0 if none up to 1 GiB does.
template <class Ok>
std::size_t smallest(Ok&& ok) {
    std::size_t lo = 0, hi = 1 << 16;
    while (!ok(hi)) {
        if (hi >= (std::size_t{1} << 30)) return 0;
        lo = hi;
        hi *= 2;
    }
    while (lo + 1 < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        (ok(mid) ? hi : lo) = mid;
    }
    return hi;
}

// Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".
json scaled(const json& c) {
    json inputs = c["inputs"];
    if (!c.contains("scale")) return inputs;
    for (const auto& [key, n] : c["scale"].items()) {
        const json src = inputs[key];
        json list = json::array();
        for (std::size_t i = 0; i < n.get<std::size_t>(); ++i) {
            json item = src[i % src.size()];
            if (item.is_object() && item.contains("id") && item["id"].is_number_integer())
                item["id"] = item["id"].get<std::int64_t>() + static_cast<std::int64_t>(i / src.size() * src.size());
            list.push_back(std::move(item));
        }
        inputs[key] = std::move(list);
    }
    return inputs;
}

// Deep equality where numbers compare with a small relative tolerance.
bool close(const json& a, const json& b) {
    if (a.is_number() && b.is_number()) {
        const double x = a.get<double>(), y = b.get<double>();
        return x == y || std::fabs(x - y) <= 1e-9 * std::max(std::fabs(x), std::fabs(y));
    }
    if (a.is_array() && b.is_array()) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (!close(a[i], b[i])) return false;
        return true;
    }
    if (a.is_object() && b.is_object()) {
        if (a.size() != b.size()) return false;
        for (const auto& [k, v] : a.items())
            if (!b.contains(k) || !close(v, b[k])) return false;
        return true;
    }
    return a == b;
}

struct Loaded {
    std::vector<unsigned char> buf;
    microjet_program program{};
};

bool load(Loaded& l, const std::string& text, std::size_t size, microjet_problem* problem = nullptr) {
    l.buf.assign(size ? size : 1, 0);
    return microjet_load_json(&l.program, text.data(), text.size(), l.buf.data(), size, problem) == MICROJET_OK;
}

// Starts a run in `arena`, sets the inputs, evaluates and writes the outputs into `out`.
microjet_status evaluate(const microjet_program& p, unsigned char* arena, std::size_t arena_size, const std::string& inputs, std::vector<char>& out,
                         microjet_run& run) {
    microjet_status s = microjet_begin_in(&run, &p, arena, arena_size);
    if (s == MICROJET_OK) s = microjet_set_inputs_json(&run, inputs.data(), inputs.size());
    if (s == MICROJET_OK) s = microjet_eval(&run);
    std::size_t len = 0;
    if (s == MICROJET_OK) s = microjet_get_outputs_json(&run, out.data(), out.size(), &len);
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    std::string json_out, dir, filter;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--json" && i + 1 < argc) json_out = argv[++i];
        else if (dir.empty()) dir = a;
        else filter = a;
    }
    if (dir.empty()) {
        std::cerr << "usage: bench-micro <cases dir> [--json out.json] [filter]\n";
        return 2;
    }
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.path().extension() == ".json" && e.path().filename().string().find(filter) != std::string::npos) files.push_back(e.path());
    std::sort(files.begin(), files.end());

    json results = json::array();
    for (const auto& f : files) {
        std::ifstream in(f);
        const json c = json::parse(in);
        const std::string name = c["name"], text = c["program"].dump(), inputs = scaled(c).dump();

        // Check the outputs first, with room to spare.
        Loaded big;
        microjet_problem problem;
        if (!load(big, text, std::size_t{1} << 24, &problem)) {
            char why[256];
            microjet_problem_format(&problem, why, sizeof why);
            std::cerr << name << ": " << why << "\n";
            return 1;
        }
        std::vector<unsigned char> arena(std::size_t{1} << 28);
        std::vector<char> out(std::size_t{1} << 20);
        microjet_run run;
        if (evaluate(big.program, arena.data(), arena.size(), inputs, out, run) != MICROJET_OK) {
            std::cerr << name << ": " << microjet_run_error(&run) << "\n";
            return 1;
        }
        if (!close(json::parse(out.data()), c["outputs"])) {
            std::cerr << name << ": outputs differ from the case file:\n  got  " << out.data() << "\n  want " << c["outputs"].dump() << "\n";
            return 1;
        }

        const std::size_t load_bytes = smallest([&](std::size_t n) {
            Loaded l;
            return load(l, text, n);
        });
        const std::size_t run_bytes = smallest([&](std::size_t n) {
            std::vector<unsigned char> a(n ? n : 1);
            std::vector<char> o(std::size_t{1} << 20);
            microjet_run r;
            return evaluate(big.program, a.data(), n, inputs, o, r) == MICROJET_OK;
        });
        const std::size_t program_bytes = microjet_program_size(&big.program);

#if defined(MICROJET_BYTECODE) && MICROJET_BYTECODE // not in a micro-jet from before bytecode, to compare with
#define BENCH_BYTECODE 1
        std::vector<unsigned char> code(std::size_t{1} << 20), scratch(std::size_t{1} << 24);
        std::size_t code_len = 0;
        if (microjet_compile(text.data(), text.size(), code.data(), code.size(), &code_len, scratch.data(), scratch.size(), nullptr) != MICROJET_OK) {
            std::cerr << name << ": does not compile to bytecode\n";
            return 1;
        }
        const std::size_t bytecode_load_bytes = smallest([&](std::size_t n) {
            std::vector<unsigned char> b(n ? n : 1);
            microjet_program p;
            return microjet_load_bytecode(&p, code.data(), code_len, b.data(), n, nullptr) == MICROJET_OK;
        });
#endif

        unsigned char* buf = big.buf.data();
        const std::size_t buf_size = big.buf.size();
        const double load_ns = time_ns([&] {
            microjet_program p;
            keep(microjet_load_json(&p, text.data(), text.size(), buf, buf_size, nullptr));
        });
#ifdef BENCH_BYTECODE
        const double bytecode_ns = time_ns([&] {
            microjet_program p;
            keep(microjet_load_bytecode(&p, code.data(), code_len, buf, buf_size, nullptr));
        });
#endif
        load(big, text, buf_size); // timing reused the buffer
        const double json_ns = time_ns([&] { keep(evaluate(big.program, arena.data(), arena.size(), inputs, out, run)); });
        // the run from the last round has its inputs set: evaluate it again and again
        const double eval_ns = time_ns([&] { keep(microjet_eval(&run)); });
        std::size_t len = 0;
        if (microjet_get_outputs_json(&run, out.data(), out.size(), &len) != MICROJET_OK || !close(json::parse(out.data()), c["outputs"])) {
            std::cerr << name << ": outputs differ after evaluating again: " << out.data() << "\n";
            return 1;
        }

        std::printf("%-18s load     %12.1f µs  buffer %10.1f KiB  program %8.1f KiB\n", name.c_str(), load_ns / 1e3, load_bytes / 1024.0,
                    program_bytes / 1024.0);
#ifdef BENCH_BYTECODE
        std::printf("%-18s bytecode %12.1f µs  buffer %10.1f KiB  file    %8.1f KiB\n", name.c_str(), bytecode_ns / 1e3,
                    bytecode_load_bytes / 1024.0, code_len / 1024.0);
#endif
        std::printf("%-18s evaluate %12.1f µs  arena  %10.1f KiB\n", name.c_str(), eval_ns / 1e3, run_bytes / 1024.0);
        std::printf("%-18s json     %12.1f µs\n", name.c_str(), json_ns / 1e3);
        results.push_back({{"case", name}, {"phase", "load"}, {"ns", load_ns}, {"allocs", 0}, {"peak_bytes", load_bytes}, {"program_bytes", program_bytes}});
#ifdef BENCH_BYTECODE
        results.push_back({{"case", name}, {"phase", "bytecode"}, {"ns", bytecode_ns}, {"allocs", 0}, {"peak_bytes", bytecode_load_bytes}, {"bytecode_bytes", code_len}});
#endif
        results.push_back({{"case", name}, {"phase", "evaluate"}, {"ns", eval_ns}, {"allocs", 0}, {"peak_bytes", run_bytes}});
        results.push_back({{"case", name}, {"phase", "json"}, {"ns", json_ns}, {"allocs", 0}, {"peak_bytes", run_bytes}});
    }

    if (!json_out.empty()) {
        std::ofstream o(json_out);
        o << json{{"runtime", "micro"}, {"results", results}}.dump(2) << "\n";
        if (!o) {
            std::cerr << "cannot write " << json_out << "\n";
            return 1;
        }
    }
    return 0;
}
