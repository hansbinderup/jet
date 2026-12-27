// Benchmarks the C++ runtime on bench/cases with Google Benchmark.
// Usage: bench-cpp [benchmark flags] <cases dir> [filter]
//   e.g. bench-cpp --benchmark_out=cpp.json --benchmark_out_format=json bench/cases
//
// For each case it times "load" (parse the program text and check it),
// "evaluate" (run the loaded program on parsed inputs) and "json" (the whole
// round: inputs from JSON text, evaluate, outputs to JSON text). Memory comes from a
// counting operator new, over one extra run after the timed ones: "allocs"
// and "bytes" allocated, and "peak_bytes" in use at once.
#include <jet/jet.hpp>

#include <benchmark/benchmark.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <new>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = jet::Json;

// ---- Allocation counting -------------------------------------------------

namespace {
std::atomic<bool> counting{false};
std::atomic<std::int64_t> allocs{0}, total_bytes{0}, live_bytes{0}, peak_bytes{0};

// Each block carries its size in a header so delete can update live_bytes.
constexpr std::size_t kHeader = alignof(std::max_align_t);

void* counted_alloc(std::size_t n) {
    void* p = std::malloc(n + kHeader);
    if (!p) throw std::bad_alloc();
    *static_cast<std::size_t*>(p) = n;
    if (counting.load(std::memory_order_relaxed)) {
        allocs.fetch_add(1, std::memory_order_relaxed);
        total_bytes.fetch_add(static_cast<std::int64_t>(n), std::memory_order_relaxed);
        const auto live = live_bytes.fetch_add(static_cast<std::int64_t>(n), std::memory_order_relaxed) + static_cast<std::int64_t>(n);
        auto peak = peak_bytes.load(std::memory_order_relaxed);
        while (live > peak && !peak_bytes.compare_exchange_weak(peak, live, std::memory_order_relaxed)) {}
    }
    return static_cast<char*>(p) + kHeader;
}

void counted_free(void* q) noexcept {
    if (!q) return;
    void* p = static_cast<char*>(q) - kHeader;
    if (counting.load(std::memory_order_relaxed))
        live_bytes.fetch_sub(static_cast<std::int64_t>(*static_cast<std::size_t*>(p)), std::memory_order_relaxed);
    std::free(p);
}

// Runs fn once with counting on and reports allocations, bytes and peak bytes in use as counters.
template <class Fn>
void measure_memory(benchmark::State& state, Fn&& fn) {
    allocs = 0;
    total_bytes = 0;
    live_bytes = 0;
    peak_bytes = 0;
    counting = true;
    fn();
    counting = false;
    state.counters["allocs"] = static_cast<double>(allocs);
    state.counters["bytes"] = benchmark::Counter(static_cast<double>(total_bytes), benchmark::Counter::kDefaults, benchmark::Counter::kIs1024);
    state.counters["peak_bytes"] = benchmark::Counter(static_cast<double>(peak_bytes), benchmark::Counter::kDefaults, benchmark::Counter::kIs1024);
}
}  // namespace

void* operator new(std::size_t n) { return counted_alloc(n); }
void* operator new[](std::size_t n) { return counted_alloc(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
    try { return counted_alloc(n); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
    try { return counted_alloc(n); } catch (...) { return nullptr; }
}
void operator delete(void* p) noexcept { counted_free(p); }
void operator delete[](void* p) noexcept { counted_free(p); }
void operator delete(void* p, std::size_t) noexcept { counted_free(p); }
void operator delete[](void* p, std::size_t) noexcept { counted_free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { counted_free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { counted_free(p); }

// ---- Cases ---------------------------------------------------------------

namespace {
struct Case {
    std::string name;
    std::string text;  // the program as JSON text, as a device would receive it
    json inputs;
    json outputs;
};

// Repeats each list named in "scale" up to its length; copy k adds k * length to an element's "id".
json scaled(const json& c) {
    json inputs = c["inputs"];
    if (!c.contains("scale")) return inputs;
    for (const auto& [key, n] : c["scale"].items()) {
        const json src = inputs[key];
        json list = json::array();
        for (std::size_t i = 0; i < n.get<std::size_t>(); ++i) {
            json item = src[i % src.size()];
            if (item.is_object() && item.contains("id") && item["id"].is_int())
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

std::vector<Case> load_cases(const fs::path& dir, const std::string& filter) {
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.path().extension() == ".json" && e.path().filename().string().find(filter) != std::string::npos) files.push_back(e.path());
    std::sort(files.begin(), files.end());
    std::vector<Case> cases;
    for (const auto& f : files) {
        std::ifstream in(f, std::ios::binary);
        const json c = json::parse(std::string(std::istreambuf_iterator<char>(in), {}));
        cases.push_back({c["name"].string(), c["program"].dump(), scaled(c), c["outputs"]});
    }
    return cases;
}
}  // namespace

int main(int argc, char** argv) {
    benchmark::Initialize(&argc, argv);
    if (argc < 2) {
        std::cerr << "usage: bench-cpp [benchmark flags] <cases dir> [filter]\n";
        return 2;
    }
    static std::vector<Case> cases = load_cases(argv[1], argc > 2 ? argv[2] : "");

    for (const auto& c : cases) {
        const jet::Program check = jet::Program::parse(c.text);
        const json got = check.evaluate(c.inputs);
        if (!close(got, c.outputs)) {
            std::cerr << c.name << ": outputs differ from the case file:\n  got  " << got.dump() << "\n  want " << c.outputs.dump() << "\n";
            return 1;
        }
        benchmark::RegisterBenchmark((c.name + "/load").c_str(), [&c](benchmark::State& state) {
            for (auto _ : state) {
                jet::Program p = jet::Program::parse(c.text);
                benchmark::DoNotOptimize(p);
            }
            measure_memory(state, [&] { benchmark::DoNotOptimize(jet::Program::parse(c.text)); });
        });
        benchmark::RegisterBenchmark((c.name + "/evaluate").c_str(), [&c](benchmark::State& state) {
            const jet::Program p = jet::Program::parse(c.text);
            for (auto _ : state) {
                json out = p.evaluate(c.inputs);
                benchmark::DoNotOptimize(out);
            }
            measure_memory(state, [&] { benchmark::DoNotOptimize(p.evaluate(c.inputs)); });
        });
        benchmark::RegisterBenchmark((c.name + "/json").c_str(), [&c](benchmark::State& state) {
            const jet::Program p = jet::Program::parse(c.text);
            const std::string inputs = c.inputs.dump();
            for (auto _ : state) {
                std::string out = p.evaluate_text(inputs).dump();
                benchmark::DoNotOptimize(out);
            }
            measure_memory(state, [&] { benchmark::DoNotOptimize(p.evaluate_text(inputs).dump()); });
        });
    }

    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();
    return 0;
}
