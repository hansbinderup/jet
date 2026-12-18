// libFuzzer harness for the C++ runtime. Checks the contract every runtime shares
// (fuzz/README.md):
//   1. validate_text() never throws, whatever the bytes.
//   2. Program::parse() throws only jet::Error.
//   3. validate_text() reports no problems exactly when Program::parse() succeeds.
//   4. evaluate() throws only jet::RuntimeError.
// Built with ASan and UBSan, so memory errors and undefined behaviour also count as bugs.
#include <jet/jet.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

using json = nlohmann::json;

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

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string bytes(reinterpret_cast<const char*>(data), size);
    const std::size_t nul = bytes.find('\0');
    const std::string text = bytes.substr(0, nul);
    const std::string inputs_text = nul == std::string::npos ? "{}" : bytes.substr(nul + 1);

    std::vector<jet::Problem> problems;
    try {
        problems = jet::validate_text(text, functions());
    } catch (const std::exception& e) {
        bug("validate_text threw", e.what());
    }

    std::optional<jet::Program> program;
    try {
        program.emplace(jet::Program::parse(text, functions()));
    } catch (const jet::Error& e) {
        if (problems.empty()) bug("parse failed but validate found no problems", e.what());
        return 0;
    } catch (const std::exception& e) {
        bug("parse threw something other than jet::Error", e.what());
    }
    if (!problems.empty()) bug("validate found problems but parse succeeded", problems.front().message);

    const json inputs = json::parse(inputs_text, nullptr, false);
    if (inputs.is_discarded()) return 0;
    try {
        program->evaluate(inputs);
    } catch (const jet::RuntimeError&) {
    } catch (const std::exception& e) {
        bug("evaluate threw something other than jet::RuntimeError", e.what());
    }
    return 0;
}
