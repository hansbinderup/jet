// libFuzzer harness for micro-jet. micro-jet must survive any rule and any inputs, with fixed
// buffers, and agree with the full C++ runtime on everything it accepts:
//   1. Loading returns MICROJET_OK, MICROJET_ERR_LOAD or MICROJET_ERR_NO_MEMORY, and never touches
//      memory outside the buffers it was given (ASan, UBSan).
//   2. A rule micro-jet loads, the C++ runtime loads too: micro-jet is a subset. A rule the C++
//      runtime rejects, micro-jet rejects.
//   3. When both evaluate, they give the same outputs, or both fail at runtime.
//   4. Evaluating with an arena of any size, and loading into a buffer of any size, fail cleanly
//      (MICROJET_ERR_NO_MEMORY) or succeed.
//   5. A run that is used again and again, with inputs that are set one by one, replaced, wrong and
//      corrected, gives what a fresh run with the same inputs gives. ASan can't see one input
//      overwrite another inside the arena, but the outputs show it.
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

using json = jet::Json;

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
            for (const json& x : {a[0], a[1], a[2]})
                if (!std::isfinite(x.get<double>())) throw std::runtime_error("boom");  // as fn_limit does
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
int fn_fail(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "boom");
    return 1;
}
int fn_limit(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const json a = json::parse(std::string_view(args, n));
    for (const json& x : {a[0], a[1], a[2]})
        if (x.is_null()) return fn_fail(nullptr, args, n, out, size);  // was NaN or infinite
    return reply(std::min(std::max(a[0].get<double>(), a[1].get<double>()), a[2].get<double>()), out, size);
}
int fn_bad_result(void*, const char*, std::size_t, char* out, std::size_t size) { return reply("oops", out, size); }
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

std::optional<json> parse(const std::string& text) {
    try {
        return json::parse(text);
    } catch (const jet::JsonError&) {
        return std::nullopt;
    }
}

// An allocator that counts what it lends and runs dry after `budget` blocks.
struct Pool {
    std::size_t live = 0, calls = 0, budget = 0;
};
void* pool_alloc(void* user, std::size_t size) {
    auto* p = static_cast<Pool*>(user);
    if (p->calls++ >= p->budget) return nullptr;
    auto* b = static_cast<std::size_t*>(std::malloc(size + 16));
    if (!b) return nullptr;
    *b = size;
    p->live += size;
    return reinterpret_cast<unsigned char*>(b) + 16;
}
void pool_free(void* user, void* ptr) {
    auto* b = reinterpret_cast<std::size_t*>(static_cast<unsigned char*>(ptr) - 16);
    static_cast<Pool*>(user)->live -= *b;
    std::free(b);
}

// A value of the same type with other contents, so that reading an old or overwritten value shows.
json changed(const json& v) {
    if (v.is_bool()) return !v.get<bool>();
    if (v.is_int()) return v.get<std::int64_t>() > 0 ? v.get<std::int64_t>() - 1 : v.get<std::int64_t>() + 1;
    if (v.is_double()) return v.get<double>() + 1;
    if (v.is_string()) return v.string() + "~";
    if (v.is_array()) {
        json out = json::array();
        for (const json& x : v) out.push_back(changed(x));
        if (v.size() > 0) out.push_back(v[0]);
        return out;
    }
    if (v.is_object()) {
        json out = json::object();
        for (const auto& [key, x] : v.items()) out[key] = changed(x);
        return out;
    }
    return v;
}

// The value with its last part replaced by null, which no type micro-jet has accepts: a list or
// record is read up to there. A record can also end in a member its type doesn't have, which is
// ignored, so the value may still be right.
json wrong(const json& v) {
    json out = v;
    if (v.is_array() && v.size() > 0) {
        out[v.size() - 1] = wrong(v[v.size() - 1]);
    } else if (v.is_object() && v.size() > 0) {
        const std::string& last = v.items().back().key;
        out[last] = wrong(v[last]);
    } else {
        out = json();
    }
    return out;
}

// What a run answers with the inputs it has: the status, and the outputs or the error.
struct Answer {
    microjet_status status;
    std::string text;
};
Answer answer(microjet_run* run) {
    static char out[sizeof outputs];
    microjet_status s = microjet_eval(run);
    if (s != MICROJET_OK) return {s, microjet_run_error(run)};
    s = microjet_get_outputs_json(run, out, sizeof out, nullptr);
    return {s, s == MICROJET_OK ? out : ""};
}

// One run fed with inputs over and over, next to the inputs it should have by now.
class Reused {
public:
    Reused(const microjet_program& program, const microjet_allocator* allocator) : program_(program) {
        ok_ = (allocator ? microjet_begin_alloc(&run_, &program, allocator)
                         : microjet_begin_in(&run_, &program, arena, sizeof arena)) == MICROJET_OK;
    }
    ~Reused() {
        if (ok_) microjet_end(&run_);
    }
    Reused(const Reused&) = delete;
    Reused& operator=(const Reused&) = delete;

    // Sets the inputs, of which the one named `bad` (if any) is wrong. False when out of memory.
    bool set(const json& values, const std::string* bad = nullptr) {
        const std::string text = values.dump();
        const microjet_status s = microjet_set_inputs_json(&run_, text.data(), text.size());
        if (s == MICROJET_ERR_NO_MEMORY) return false;
        if (s != (bad ? MICROJET_ERR_INPUT : MICROJET_OK)) bug("a reused run took inputs differently", microjet_status_name(s) + (" " + text));
        for (const auto& [name, value] : values.items()) {
            const bool failed = bad && name == *bad;
            json kept = json::object();
            for (const auto& [n, v] : inputs_.items())
                if (n != name) kept[n] = v;
            if (!failed) kept[name] = value;
            inputs_ = kept;
            if (failed) break;
        }
        return true;
    }

    // The same through the setter for its type, if it has one.
    bool set_typed(const std::string& name, const json& value) {
        const int i = microjet_input_index(&program_, name.c_str());
        const microjet_type type = microjet_input_type(&program_, i);
        microjet_status s;
        if (type == MICROJET_TYPE_STRING) s = microjet_set_string(&run_, i, value.string().data(), value.string().size());
        else if (type == MICROJET_TYPE_INT) s = microjet_set_int(&run_, i, value.get<std::int64_t>());
        else if (type == MICROJET_TYPE_DOUBLE) s = microjet_set_double(&run_, i, value.get<double>());
        else return set(one(name, value));
        if (s == MICROJET_ERR_NO_MEMORY) return false;
        if (s != MICROJET_OK) bug("a setter refused an input", name + " " + value.dump());
        inputs_[name] = value;
        return true;
    }

    bool reset() {
        inputs_ = json::object();
        return microjet_reset(&run_) == MICROJET_OK;
    }

    // Evaluates, and compares with a fresh run. False when either is out of memory.
    bool check(const char* when) {
        const Answer mine = answer(&run_);
        const std::string text = inputs_.dump();
        microjet_run fresh;
        microjet_status s = microjet_begin_in(&fresh, &program_, fresh_arena, sizeof fresh_arena);
        if (s == MICROJET_OK) s = microjet_set_inputs_json(&fresh, text.data(), text.size());
        if (s == MICROJET_ERR_NO_MEMORY || mine.status == MICROJET_ERR_NO_MEMORY) return false;
        if (s != MICROJET_OK) bug("a fresh run refused inputs a reused one took", text);
        const Answer want = answer(&fresh);
        if (want.status == MICROJET_ERR_NO_MEMORY) return false;
        if (mine.status != want.status || mine.text != want.text)
            bug("a reused run differs from a fresh one", std::string(when) + ", with " + text + ": " + microjet_status_name(mine.status) +
                                                             " " + mine.text + ", fresh " + microjet_status_name(want.status) + " " + want.text);
        return true;
    }

    static json one(const std::string& name, const json& value) {
        json out = json::object();
        out[name] = value;
        return out;
    }

    bool ok() const { return ok_; }

private:
    alignas(16) static inline unsigned char fresh_arena[sizeof arena];
    const microjet_program& program_;
    microjet_run run_;
    bool ok_;
    json inputs_ = json::object();
};

// Whether a run takes this value for an input.
bool takes(const microjet_program& program, const std::string& name, const json& value) {
    const std::string text = Reused::one(name, value).dump();
    microjet_run run;
    return microjet_begin_in(&run, &program, arena, sizeof arena) == MICROJET_OK &&
           microjet_set_inputs_json(&run, text.data(), text.size()) == MICROJET_OK;
}

// Feeds one run the inputs, others of the same types, and wrong ones, and compares every answer.
void reuse(const microjet_program& program, const json& inputs, const microjet_allocator* allocator, std::size_t seed) {
    json a = json::object(), b = json::object();
    std::vector<std::string> names;
    for (const auto& [name, value] : inputs.items()) {
        if (name.find('\0') != std::string::npos || microjet_input_index(&program, name.c_str()) < 0) continue;
        a[name] = value;
        b[name] = changed(value);
        names.push_back(name);
    }
    std::vector<json> wrongs;
    for (const std::string& name : names) {
        const json half = wrong(b[name]);
        wrongs.push_back(takes(program, name, half) ? json() : half);
    }
    Reused run(program, allocator);
    if (!run.ok() || !run.set(a) || !run.check("the first time") || names.empty()) return;
    for (std::size_t round = 0; round < std::min<std::size_t>(names.size(), 3); ++round) {
        const std::size_t at = (seed + round) % names.size();
        const std::string& name = names[at];
        const std::string& other = names[(seed / 7 + round) % names.size()];
        json bad = b;
        bad[name] = wrongs[at];
        if (!run.set(bad, &name) || !run.check("after a wrong input")) return;
        if (!run.set_typed(name, a[name]) || !run.check("after correcting it")) return;
        if (!run.set(bad, &name) || !run.set_typed(other, a[other]) || !run.set(Reused::one(name, b[name])) || !run.check("after another input"))
            return;
        if (!run.set(a) || !run.check("with every input replaced")) return;
    }
    if (run.reset() && run.set(b)) run.check("after a reset");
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

    const std::optional<json> inputs = parse(inputs_text);
    if (!inputs) return 0;
    std::optional<json> want;
    try {
        want = full->evaluate(*inputs);
    } catch (const jet::RuntimeError&) {
    }

    const std::string in = inputs->dump();
    const microjet_status got = microjet_evaluate_json(&prog, in.data(), in.size(), outputs, sizeof outputs);
    if (got == MICROJET_ERR_NO_MEMORY) return 0;  // a big input or a big list: the device's limit, not a bug
    if (got == MICROJET_OK) {
        if (!want) bug("micro-jet evaluated where the C++ runtime failed", outputs);
        const std::optional<json> mine = parse(outputs);
        if (!mine) bug("micro-jet wrote invalid outputs JSON", outputs);
        // Compare with the C++ outputs as JSON text says them: a NaN or infinite double is null there.
        const json theirs = json::parse(want->dump());
        if (*mine != theirs) bug("outputs differ", "micro-jet " + mine->dump() + ", C++ " + theirs.dump());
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

    // One run used many times, in a buffer and then with an allocator, where ASan sees every block.
    if (inputs->is_object() && got != MICROJET_ERR_INPUT) {
        reuse(prog, *inputs, nullptr, size);
        Pool pool;
        pool.budget = static_cast<std::size_t>(-1);
        const microjet_allocator allocator{pool_alloc, pool_free, &pool, 1 << 20};
        reuse(prog, *inputs, &allocator, size);
        if (pool.live) bug("a reused run kept memory", std::to_string(pool.live) + " bytes");
    }

    // With memory from an allocator: the same result as in the buffer (or NO_MEMORY at the cap),
    // and everything given back. Then with an allocator that runs dry part of the way.
    for (const std::size_t budget : {static_cast<std::size_t>(-1), size % 24}) {
        Pool pool;
        pool.budget = budget;
        const microjet_allocator allocator{pool_alloc, pool_free, &pool, 1 << 20};
        microjet_program pooled;
        microjet_status s = microjet_load_json_alloc(&pooled, text.data(), text.size(), micro_functions, 4, &allocator, &problem);
        static char pooled_out[sizeof outputs];
        if (s == MICROJET_OK) s = microjet_evaluate_json(&pooled, in.data(), in.size(), pooled_out, sizeof pooled_out);
        else if (s != MICROJET_ERR_NO_MEMORY || budget == static_cast<std::size_t>(-1))
            bug("an allocator changed the load", microjet_status_name(s));
        if (s != got && s != MICROJET_ERR_NO_MEMORY) bug("an allocator changed the result", microjet_status_name(s));
        if (s == MICROJET_OK && std::strcmp(pooled_out, outputs) != 0) bug("an allocator changed the outputs", pooled_out);
        microjet_program_free(&pooled);
        if (pool.live) bug("memory not given back to the allocator", std::to_string(pool.live) + " bytes");
    }

    // Loading into a small buffer, which the program and the loader's scratch space share, must
    // load the same way or report that the buffer is too small. (This reuses the buffer, so it
    // comes last.)
    const microjet_status reloaded =
        microjet_load_json_with(&prog, text.data(), text.size(), micro_functions, 4, buf, (size * 37) % 16384, &problem);
    if (reloaded != MICROJET_OK && reloaded != MICROJET_ERR_NO_MEMORY)
        bug("a small buffer changed the load", microjet_status_name(reloaded));
    return 0;
}
