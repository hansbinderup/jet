// Runs cases for fuzz/compare/compare.py, which explains the protocol, on micro-jet. A rule outside
// micro-jet's subset, or too big for the buffers here, gives {"unsupported": why}. The C++ runtime's
// JSON type only reads the host functions' arguments and writes the replies.
#include <jet/jet.hpp>

#define MICROJET_IMPLEMENTATION
#include <microjet.h>

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>

using jet::Json;

static int reply(const Json& value, char* out, std::size_t size) {
    const std::string text = value.dump();
    if (text.size() + 1 > size) {
        std::snprintf(out, size, "result too large");
        return 1;
    }
    std::memcpy(out, text.c_str(), text.size() + 1);
    return 0;
}
static int fn_boom(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "boom");
    return 1;
}
// Arguments are JSON text, where micro-jet writes NaN and infinity as null; the other runtimes pass the
// number. That is a limit of its host functions, so such a case says nothing about the rule.
static bool lost_argument = false;
static int fn_limit(void*, const char* args, std::size_t n, char* out, std::size_t size) {
    const Json a = Json::parse(std::string_view(args, n));
    for (const Json& x : a)
        if (!x.is_number()) {
            lost_argument = true;
            return fn_boom(nullptr, args, n, out, size);
        }
    const double x = a[0].get<double>(), lo = a[1].get<double>(), hi = a[2].get<double>();
    return reply(x < lo ? lo : x > hi ? hi : x, out, size);
}
static int fn_bad_result(void*, const char*, std::size_t, char* out, std::size_t size) { return reply("oops", out, size); }
static const microjet_function functions[] = {
    {"limit", "double, double, double -> double", fn_limit, nullptr},
    {"count_keys", "json -> int", fn_boom, nullptr},  // json is outside the subset, so these never run
    {"echo", "json -> json", fn_boom, nullptr},
    {"bad_result", "int -> int", fn_bad_result, nullptr},
    {"boom", "int -> int", fn_boom, nullptr},
};

static std::string run(const std::string& program, const std::string& inputs, std::uint32_t max_work) {
    alignas(16) static unsigned char buf[1 << 20];
    static char out[1 << 18];
    microjet_program prog{};
    microjet_problem problem{};
    const microjet_status loaded = microjet_load_json_with(&prog, program.data(), program.size(), functions,
                                                           sizeof functions / sizeof *functions, buf, sizeof buf, &problem);
    if (loaded == MICROJET_ERR_NO_MEMORY) return R"({"unsupported":"the rule needs more memory"})";
    if (loaded == MICROJET_ERR_LOAD) {
        if (std::strcmp(problem.code, "unsupported") == 0) return Json{{"unsupported", problem.message}}.dump();
        Json p = {{"code", problem.code}, {"message", problem.message}, {"path", problem.path}};
        if (problem.line > 0) {
            p["line"] = problem.line;
            p["column"] = problem.column;
        }
        Json list = Json::array();
        list.push_back(p);
        return Json{{"problems", list}}.dump();
    }
    if (loaded != MICROJET_OK) return Json{{"crash", microjet_status_name(loaded)}}.dump();
    prog.max_work = max_work;
    lost_argument = false;
    const microjet_status status = microjet_evaluate_json(&prog, inputs.data(), inputs.size(), out, sizeof out);
    if (lost_argument) return R"({"unsupported":"a host function argument that isn't finite"})";
    if (status == MICROJET_OK) return std::string("{\"outputs\":") + out + "}";
    if (status == MICROJET_ERR_NO_MEMORY) return R"({"unsupported":"the evaluation needs more memory"})";
    return Json{{"error", out}}.dump();
}

int main() {
    for (std::string line; std::getline(std::cin, line);) {
        const std::size_t tab = line.find('\t'), last = line.rfind('\t');
        const auto max_work = static_cast<std::uint32_t>(std::stoul(line.substr(last + 1)));
        std::cout << run(line.substr(0, tab), line.substr(tab + 1, last - tab - 1), max_work) << std::endl;
    }
}
