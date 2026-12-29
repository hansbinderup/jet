// libFuzzer harness for micro-jet's bytecode loader. A device may load bytecode it downloaded, so
// the loader must survive any bytes:
//   1. Loading bytes that start with "JETB" returns MICROJET_OK, MICROJET_ERR_LOAD or
//      MICROJET_ERR_NO_MEMORY, and never touches memory outside the buffers it was given (ASan,
//      UBSan). A failed load names a problem code.
//   2. Loading into a smaller buffer gives the same result or MICROJET_ERR_NO_MEMORY.
//   3. microjet_bytecode_hash reads any bytecode header.
//   4. Bytecode that loads is checked (MICROJET_VERIFY), so evaluating it with any inputs returns
//      a status and never touches memory it shouldn't, nor runs forever (libFuzzer's -timeout).
//      Such an input is 0xBC, the bytecode's length (2 bytes, little-endian), the bytecode, then
//      the inputs JSON. The harness rewrites the bytecode's checksum first, so damage gets past
//      the CRC to the verifier, as bytes made on purpose would.
// Any other input is a rule in the shared format (rule text, then NUL and inputs JSON; see
// fuzz/README.md), and checks the compiler:
//   5. A rule that loads from JSON compiles, its bytecode loads, and evaluating it gives exactly
//      the same status and outputs as the rule loaded from JSON.
//   6. Compiling into a buffer that is too small fails with MICROJET_ERR_NO_MEMORY and reports
//      the size it needs.
#define MICROJET_IMPLEMENTATION
#define MICROJET_VERIFY 1
#include <microjet.h>
#if !MICROJET_VERIFY
#error "the harness evaluates damaged bytecode, which is safe only with MICROJET_VERIFY"
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

[[noreturn]] void bug(const char* what, const std::string& detail) {
    std::fprintf(stderr, "\nMICROJET BYTECODE FUZZ BUG: %s: %s\n", what, detail.c_str());
    std::abort();
}

int fn_limit(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "1.0");
    return 0;
}
int fn_fail(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "boom");
    return 1;
}
// The shared host functions (fuzz/README.md). Their results don't matter here: both sides of a
// comparison call the same ones.
const microjet_function functions[] = {
    {"limit", "double, double, double -> double", fn_limit, nullptr},
    {"count_keys", "json -> int", fn_fail, nullptr},
    {"bad_result", "int -> int", fn_fail, nullptr},
    {"boom", "int -> int", fn_fail, nullptr},
};
constexpr int n_functions = 4;

alignas(16) unsigned char buf[192 * 1024];
alignas(16) unsigned char buf2[192 * 1024];
alignas(16) unsigned char scratch[192 * 1024];
unsigned char code[64 * 1024];
char out_json[64 * 1024];
char out_bytecode[64 * 1024];

bool loaded_ok(microjet_status s) { return s == MICROJET_OK || s == MICROJET_ERR_LOAD || s == MICROJET_ERR_NO_MEMORY; }

void check_problem(microjet_status s, const microjet_problem& problem) {
    if (s == MICROJET_ERR_LOAD && !problem.code[0]) bug("a failed load names no problem code", "");
}

// Loads the bytecode, and evaluates it with the inputs if it loads.
void fuzz_bytecode(const std::uint8_t* data, std::size_t size, const char* inputs, std::size_t inputs_len) {
    microjet_program prog;
    microjet_problem problem{};
    microjet_status s = microjet_load_bytecode_with(&prog, data, size, functions, n_functions, buf, sizeof buf, &problem);
    if (!loaded_ok(s)) bug("load returned an unexpected status", microjet_status_name(s));
    check_problem(s, problem);

    // A copy that ends exactly at the input, so a read past its end is caught.
    unsigned char* exact = static_cast<unsigned char*>(std::malloc(size ? size : 1));
    std::memcpy(exact, data, size);
    const std::size_t small = (size * 37) % 8192;
    const microjet_status t = microjet_load_bytecode_with(&prog, exact, size, functions, n_functions, buf2, small, &problem);
    if (!loaded_ok(t)) bug("load into a small buffer returned an unexpected status", microjet_status_name(t));
    if (s == MICROJET_OK && t != MICROJET_OK && t != MICROJET_ERR_NO_MEMORY)
        bug("a small buffer changed the load", microjet_status_name(t));
    check_problem(t, problem);

    std::uint64_t hash = 0;
    if (microjet_is_bytecode(exact, size) && size >= 20 && microjet_bytecode_hash(exact, size, &hash) != MICROJET_OK)
        bug("bytecode_hash refused a header", "");
    std::free(exact);

    if (s != MICROJET_OK || !inputs) return;
    // Load again into the big buffer: the small one above may have been too small.
    s = microjet_load_bytecode_with(&prog, data, size, functions, n_functions, buf, sizeof buf, &problem);
    if (s != MICROJET_OK) bug("bytecode loaded once but not twice", microjet_status_name(s));
    const microjet_status got = microjet_evaluate_json(&prog, inputs, inputs_len, out_json, sizeof out_json);
    // Again in an arena of some smaller size: it must fail cleanly or give the same result.
    microjet_run run;
    microjet_status tight = microjet_begin_in(&run, &prog, scratch, (size * 37) % 4096);
    if (tight == MICROJET_OK) tight = microjet_set_inputs_json(&run, inputs, inputs_len);
    if (tight == MICROJET_OK) tight = microjet_eval(&run);
    if (tight != got && tight != MICROJET_ERR_NO_MEMORY) bug("a small arena changed the result", microjet_status_name(tight));
}

// microjet_evaluate_json, but always in the same arena. That uses what the program left of its buffer,
// which isn't the same for a rule and its bytecode, so only one of them may run out of memory.
microjet_status evaluate(const microjet_program& prog, const std::string& inputs, char* out, std::size_t size) {
    microjet_run run;
    microjet_status s = microjet_begin_in(&run, &prog, scratch, sizeof scratch);
    if (s == MICROJET_OK) s = microjet_set_inputs_json(&run, inputs.data(), inputs.size());
    if (s == MICROJET_OK) s = microjet_eval(&run);
    if (s == MICROJET_OK) return microjet_get_outputs_json(&run, out, size, nullptr);
    std::snprintf(out, size, "%s", microjet_run_error(&run));
    return s;
}

void fuzz_rule(const std::uint8_t* data, std::size_t size) {
    const std::string bytes(reinterpret_cast<const char*>(data), size);
    const std::size_t nul = bytes.find('\0');
    const std::string text = bytes.substr(0, nul);
    const std::string inputs = nul == std::string::npos ? "{}" : bytes.substr(nul + 1);

    microjet_program from_json;
    microjet_problem problem{};
    if (microjet_load_json_with(&from_json, text.data(), text.size(), functions, n_functions, buf, sizeof buf, &problem) != MICROJET_OK)
        return;

    std::size_t len = 0;
    microjet_status s = microjet_compile_with(text.data(), text.size(), functions, n_functions, code, sizeof code, &len, scratch,
                                              sizeof scratch, &problem);
    if (s == MICROJET_ERR_NO_MEMORY) return;
    if (s != MICROJET_OK) bug("a rule that loads from JSON does not compile", std::string(problem.code) + ": " + problem.message);
    if (!microjet_is_bytecode(code, len)) bug("compiled bytecode does not start with JETB", "");

    std::size_t short_len = 0;
    if (len > 0) {
        s = microjet_compile_with(text.data(), text.size(), functions, n_functions, out_bytecode, len - 1, &short_len, scratch,
                                  sizeof scratch, &problem);
        if (s != MICROJET_ERR_NO_MEMORY || short_len != len) bug("compiling into a short buffer", microjet_status_name(s));
    }

    microjet_program from_code;
    s = microjet_load_bytecode_with(&from_code, code, len, functions, n_functions, buf2, sizeof buf2, &problem);
    if (s != MICROJET_OK) bug("compiled bytecode does not load", std::string(microjet_status_name(s)) + " " + problem.code);

    const microjet_status a = evaluate(from_json, inputs, out_json, sizeof out_json);
    const microjet_status b = evaluate(from_code, inputs, out_bytecode, sizeof out_bytecode);
    if (a != b) bug("bytecode evaluates differently", std::string(microjet_status_name(a)) + " vs " + microjet_status_name(b));
    if (std::strcmp(out_json, out_bytecode) != 0) bug("bytecode gives different outputs", std::string(out_json) + " vs " + out_bytecode);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (size >= 3 && data[0] == 0xBC) {
        const std::size_t n = std::min<std::size_t>(data[1] | data[2] << 8, size - 3);
        std::string code(reinterpret_cast<const char*>(data + 3), n);
        if (n >= 4) {
            const std::uint32_t crc = microjet__crc32(reinterpret_cast<const unsigned char*>(code.data()), n - 4);
            for (int i = 0; i < 4; ++i) code[n - 4 + i] = static_cast<char>(crc >> (8 * i));
        }
        fuzz_bytecode(reinterpret_cast<const std::uint8_t*>(code.data()), n, reinterpret_cast<const char*>(data + 3 + n), size - 3 - n);
    } else if (microjet_is_bytecode(data, size)) {
        fuzz_bytecode(data, size, nullptr, 0);
    } else {
        fuzz_rule(data, size);
    }
    return 0;
}
