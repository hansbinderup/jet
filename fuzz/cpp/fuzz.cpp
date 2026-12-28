// libFuzzer harness for the C++ runtime. Checks the contract every runtime shares
// (fuzz/README.md):
//   1. validate_text() never throws, whatever the bytes.
//   2. Program::parse() throws only jet::Error.
//   3. validate_text() reports no problems exactly when Program::parse() succeeds.
//   4. evaluate() throws only jet::RuntimeError, and gives the same with the inputs as text.
// And the JSON reader and writer agree with nlohmann/json, which only this harness uses.
// Built with ASan and UBSan, so memory errors and undefined behaviour also count as bugs.
#include <jet/jet.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

using json = jet::Json;

namespace {

[[noreturn]] void bug(const char* what, const std::string& detail) {
    std::fprintf(stderr, "\nJET FUZZ BUG: %s: %s\n", what, detail.c_str());
    std::abort();
}

// The same host functions in every harness, so programs that call them load everywhere.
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

nlohmann::json to_nlohmann(const json& v) {
    if (v.is_null()) return nullptr;
    if (v.is_bool()) return v.get<bool>();
    if (v.is_int()) return v.get<std::int64_t>();
    if (v.is_double()) return v.get<double>();
    if (v.is_string()) return v.string();
    nlohmann::json out = v.is_array() ? nlohmann::json::array() : nlohmann::json::object();
    if (v.is_array())
        for (const json& x : v) out.push_back(to_nlohmann(x));
    else
        for (const auto& [key, x] : v.items()) out[key] = to_nlohmann(x);
    return out;
}

/** The brackets that are open at once: jet::Json has a limit, nlohmann/json doesn't. */
int nesting(const std::string& text) {
    int depth = 0, deepest = 0;
    bool in_string = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (in_string && c == '\\') ++i;
        else if (c == '"') in_string = !in_string;
        else if (!in_string && (c == '{' || c == '[')) deepest = std::max(deepest, ++depth);
        else if (!in_string && (c == '}' || c == ']')) --depth;
    }
    return deepest;
}

/** Parses text as jet::Json and as nlohmann::json, which must agree, and writes it and reads it back. */
std::optional<json> parse(const std::string& text) {
    std::optional<json> mine;
    std::string why;
    try {
        mine = json::parse(text);
    } catch (const jet::JsonError& e) {
        why = e.what();
    }
    // nlohmann/json skips a byte order mark and stops at a NUL byte, which JSON text may not have.
    if (text.compare(0, 1, "\xEF") == 0 || text.find('\0') != std::string::npos) {
        if (mine) bug("jet::Json read text that isn't JSON", text);
        return mine;
    }
    const nlohmann::json theirs = nlohmann::json::parse(text, nullptr, false);
    if (theirs.is_discarded() && mine) bug("jet::Json read text that isn't JSON", text);
    if (!theirs.is_discarded() && !mine && nesting(text) <= jet::JsonReader::max_depth) bug("jet::Json rejected valid JSON", why);
    if (!mine) return mine;
    if (to_nlohmann(*mine) != theirs) bug("jet::Json read something else", mine->dump() + " instead of " + theirs.dump());
    const std::string out = mine->dump();
    if (nlohmann::json::parse(out) != theirs) bug("jet::Json wrote something else", out + " instead of " + theirs.dump());
    const json back = json::parse(out);
    if (back != *mine || back.dump() != out) bug("jet::Json didn't read back what it wrote", out);
    return mine;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string bytes(reinterpret_cast<const char*>(data), size);
    const std::size_t nul = bytes.find('\0');
    const std::string text = bytes.substr(0, nul);
    const std::string inputs_text = nul == std::string::npos ? "{}" : bytes.substr(nul + 1);

    parse(text);
    std::vector<jet::Problem> problems;
    try {
        problems = jet::validate_text(text, functions());
    } catch (const std::exception& e) {
        bug("validate_text threw", e.what());
    }

    std::optional<jet::Program> program;
    try {
        // A low limit on work keeps every input fast: at the default, an instrumented runtime can take many seconds.
        program.emplace(jet::Program::parse(text, functions(), 100'000));
    } catch (const jet::Error& e) {
        if (problems.empty()) bug("parse failed but validate found no problems", e.what());
        return 0;
    } catch (const std::exception& e) {
        bug("parse threw something other than jet::Error", e.what());
    }
    if (!problems.empty()) bug("validate found problems but parse succeeded", problems.front().message);

    // Inputs as text and as a value: the same outputs, or the same error.
    const std::optional<json> inputs = parse(inputs_text);
    const auto outcome = [](const auto& evaluate) -> std::string {
        try {
            return evaluate();
        } catch (const jet::RuntimeError& e) {
            return std::string("error: ") + e.what();
        } catch (const std::exception& e) {
            bug("evaluate threw something other than jet::RuntimeError", e.what());
        }
    };
    const std::string from_text = outcome([&] { return program->evaluate_text(inputs_text); });
    if (!inputs) {
        if (from_text.rfind("error: ", 0) != 0) bug("evaluate_text took text that isn't JSON", from_text);
        return 0;
    }
    const std::string from_value = outcome([&] { return program->evaluate(*inputs).dump(); });
    if (from_text != from_value) bug("inputs as text give another result", from_text + " instead of " + from_value);
    return 0;
}
