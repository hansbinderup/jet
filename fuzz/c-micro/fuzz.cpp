// libFuzzer harness for micro-jet. micro-jet must survive any rule and any inputs, with fixed
// buffers, and agree with the full C++ runtime on everything it accepts:
//   1. Loading returns MICROJET_OK, MICROJET_ERR_LOAD or MICROJET_ERR_NO_MEMORY, and never touches
//      memory outside the buffers it was given (ASan, UBSan).
//   2. A rule micro-jet loads, the C++ runtime loads too: micro-jet is a subset. A rule the C++
//      runtime rejects, micro-jet rejects.
//   3. When both evaluate, they give the same outputs, or both fail at runtime.
//   4. Evaluating with an arena of any size, and loading into a buffer of any size, fail cleanly
//      (MICROJET_ERR_NO_MEMORY) or succeed.
// Same input format as the other fuzzers (fuzz/README.md): rule text, then NUL and inputs JSON.
#include <jet/jet.hpp>

#define MICROJET_IMPLEMENTATION
#include <microjet.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using json = nlohmann::json;

namespace {

[[noreturn]] void bug(const char* what, const std::string& detail) {
    std::fprintf(stderr, "\nMICROJET FUZZ BUG: %s: %s\n", what, detail.c_str());
    std::abort();
}

// The shared host functions (fuzz/README.md), on both sides.
const jet::Functions& functions() {
    static const jet::Functions fns = [] {
        jet::Functions f;
        f.add("limit", "double, double, double -> double", [](const json& a) -> json {
            return std::min(std::max(a[0].get<double>(), a[1].get<double>()), a[2].get<double>());
        });
        f.add("count_keys", "json -> int", [](const json& a) -> json { return a[0].size(); });
        f.add("bad_result", "int -> int", [](const json&) -> json { return "oops"; });
        f.add("boom", "int -> int", [](const json&) -> json { throw std::runtime_error("boom"); });
        return f;
    }();
    return fns;
}

int reply(const json& value, char* out, std::size_t size) {
    const std::string text = value.dump();
    if (text.size() + 1 > size) {
        std::snprintf(out, size, "result too large");
        return 1;
    }
    std::memcpy(out, text.c_str(), text.size() + 1);
    return 0;
}
int fn_limit(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(args, args + n);
    return reply(std::min(std::max(a[0].get<double>(), a[1].get<double>()), a[2].get<double>()), out, size);
}
int fn_bad_result(void*, const char*, std::size_t, char* out, std::size_t size) { return reply("oops", out, size); }
int fn_fail(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "boom");
    return 1;
}
const microjet_function micro_functions[] = {
    {"limit", "double, double, double -> double", fn_limit, nullptr},
    {"count_keys", "json -> int", fn_fail, nullptr},
    {"bad_result", "int -> int", fn_bad_result, nullptr},
    {"boom", "int -> int", fn_fail, nullptr},
};

// Fixed buffers, as on a device. Big enough for any rule under libFuzzer's -max_len.
alignas(16) unsigned char buf[192 * 1024];
alignas(16) unsigned char arena[64 * 1024];
char outputs[64 * 1024];

// Compares outputs as JSON values, so 1 and 1.0 are the same number.
bool same(const json& a, const json& b) {
    if (a.is_number() && b.is_number()) {
        if (a.is_number_float() || b.is_number_float()) return a.get<double>() == b.get<double>();
        return a == b;
    }
    if (a.type() != b.type() || a.size() != b.size()) return false;
    if (a.is_object()) {
        for (auto it = a.begin(); it != a.end(); ++it)
            if (!b.contains(it.key()) || !same(it.value(), b[it.key()])) return false;
        return true;
    }
    if (a.is_array()) {
        for (std::size_t i = 0; i < a.size(); ++i)
            if (!same(a[i], b[i])) return false;
        return true;
    }
    return a == b;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string bytes(reinterpret_cast<const char*>(data), size);
    const std::size_t nul = bytes.find('\0');
    const std::string text = bytes.substr(0, nul);
    const std::string inputs_text = nul == std::string::npos ? "{}" : bytes.substr(nul + 1);

    microjet_program prog;
    microjet_problem problem;
    const microjet_status loaded = microjet_load_json_with(&prog, text.data(), text.size(), micro_functions, 4, buf, sizeof buf,
                                                          &problem);
    if (loaded != MICROJET_OK && loaded != MICROJET_ERR_LOAD && loaded != MICROJET_ERR_NO_MEMORY)
        bug("load returned an unexpected status", microjet_status_name(loaded));

    std::optional<jet::Program> full;
    std::string full_error;
    try {
        full.emplace(jet::Program::parse(text, functions()));
    } catch (const jet::Error& e) {
        full_error = e.what();
    }
    if (loaded == MICROJET_OK && !full) bug("micro-jet loaded a rule the C++ runtime rejects", full_error);
    if (loaded != MICROJET_OK) {
        // Rejected rules that the C++ runtime accepts must be outside the subset, or too big.
        if (full && loaded == MICROJET_ERR_LOAD && std::strcmp(problem.code, "unsupported") != 0)
            bug("micro-jet rejected a rule the C++ runtime accepts", std::string(problem.code) + ": " + problem.message);
        return 0;
    }

    const json inputs = json::parse(inputs_text, nullptr, false);
    if (inputs.is_discarded()) return 0;
    std::optional<json> want;
    try {
        want = full->evaluate(inputs);
    } catch (const jet::RuntimeError&) {
    }

    const std::string in = inputs.dump();
    const microjet_status got = microjet_evaluate_json(&prog, in.data(), in.size(), outputs, sizeof outputs);
    if (got == MICROJET_ERR_NO_MEMORY) return 0;  // a big input or a big list: the device's limit, not a bug
    if (got == MICROJET_OK) {
        if (!want) bug("micro-jet evaluated where the C++ runtime failed", outputs);
        const json mine = json::parse(outputs, nullptr, false);
        if (mine.is_discarded()) bug("micro-jet wrote invalid outputs JSON", outputs);
        // Compare with the C++ outputs as JSON text says them: a NaN or infinite double is null there.
        const json theirs = json::parse(want->dump());
        if (!same(mine, theirs)) bug("outputs differ", "micro-jet " + mine.dump() + ", C++ " + theirs.dump());
    } else if (want) {
        bug("micro-jet failed where the C++ runtime evaluated", std::string(microjet_status_name(got)) + ": " + outputs);
    }

    // The same evaluation in an arena of every size up to what it needs must fail cleanly.
    const std::size_t small = size % 512;
    microjet_run run;
    microjet_status tight = microjet_begin_in(&run, &prog, arena, small);
    if (tight == MICROJET_OK) tight = microjet_set_inputs_json(&run, in.data(), in.size());
    if (tight == MICROJET_OK) tight = microjet_eval(&run);
    if (tight != got && tight != MICROJET_ERR_NO_MEMORY)
        bug("a small arena changed the result", microjet_status_name(tight));

    // Loading into a small buffer, which the program and the loader's scratch space share, must
    // load the same way or report that the buffer is too small. (This reuses the buffer, so it
    // comes last.)
    const microjet_status reloaded =
        microjet_load_json_with(&prog, text.data(), text.size(), micro_functions, 4, buf, (size * 37) % 16384, &problem);
    if (reloaded != MICROJET_OK && reloaded != MICROJET_ERR_NO_MEMORY)
        bug("a small buffer changed the load", microjet_status_name(reloaded));
    return 0;
}
