// Tests the C++ wrapper, microjet.hpp. Built with -fno-exceptions -fno-rtti, as on a microcontroller.
#include <microjet.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>

static int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                \
        }                                                              \
    } while (0)

static unsigned char g_buf[20480], g_arena[2048];

static constexpr std::string_view RULE = R"j({"jet": "0.1",
  "inputs": {"temp": "double", "boost": "bool = false", "limit": "int = 3", "room": "string = \"hall\""},
  "steps": {
    "level": "if boost then limit else clamp(round((temp - 18) / 2), 0, limit)",
    "hot": "temp >= 26 || level == limit",
    "label": "room.upper() + ' ' + string(level)"
  },
  "outputs": ["level", "hot", "label"]})j";

static void test_typed() {
    auto rules = microjet::Program::parse(RULE, g_buf);
    char why[256];
    rules.describe(why, sizeof why);
    if (!rules.ok()) std::printf("%s\n", why);
    CHECK(rules.ok());
    CHECK(rules.input_count() == 4);
    CHECK(rules.output_count() == 3);
    CHECK(rules.input("limit") == 2);
    CHECK(rules.input("nope") == -1);
    CHECK(rules.output_type(rules.output("label")) == MICROJET_TYPE_STRING);
    CHECK(rules.size() > 0 && rules.size() < sizeof g_buf);

    microjet::Run run(rules);
    CHECK(run.status() == MICROJET_OK);
    CHECK(run.set("temp", 22.0) == MICROJET_OK);
    CHECK(run.set("limit", 5) == MICROJET_OK);
    CHECK(run.set("room", "kitchen") == MICROJET_OK);
    CHECK(run.eval() == MICROJET_OK);
    CHECK(run.get_int("level").value_or(-1) == 2);
    CHECK(run.get_double("level").value_or(-1) == 2.0);
    CHECK(run.get_bool("hot").ok() && !*run.get_bool("hot"));
    CHECK(run.get_string("label").value_or("") == "KITCHEN 2");

    // Wrong type and unknown names come back as statuses, not exceptions.
    CHECK(run.set("temp", true) == MICROJET_ERR_TYPE);
    CHECK(!run.get_bool("level").ok());
    CHECK(run.get_int("nope").status() != MICROJET_OK);
    CHECK(run.set("nope", 1) != MICROJET_OK);

    // Evaluate again on the same run, with JSON inputs this time.
    CHECK(run.set_json(R"j({"temp": 30, "boost": true})j") == MICROJET_OK);
    CHECK(run.eval() == MICROJET_OK);
    char out[128];
    CHECK(run.outputs_json(out) == MICROJET_OK);
    CHECK(std::string_view(out) == R"j({"level":5,"hot":true,"label":"KITCHEN 5"})j");

    // A second run at the same time needs an arena of its own.
    microjet::Run other(rules, g_arena);
    CHECK(other.status() == MICROJET_OK);
    CHECK(other.set("temp", 18) == MICROJET_OK);
    CHECK(other.eval() == MICROJET_OK);
    CHECK(other.get_int("level").value_or(-1) == 0);
    CHECK(run.get_int("level").value_or(-1) == 5);
}

static void test_problems() {
    auto bad = microjet::Program::parse(R"j({"jet": "0.1", "inputs": {"a": "int"}, "steps": {"b": "a + c"}, "outputs": ["b"]})j", g_buf);
    CHECK(!bad);
    CHECK(bad.status() == MICROJET_ERR_LOAD);
    CHECK(std::strcmp(bad.problem().code, "unknown_name") == 0);
    char line[256];
    CHECK(bad.describe(line, sizeof line) > 0);
    CHECK(std::strstr(line, "'c'") != nullptr);

    unsigned char tiny[16];
    auto small = microjet::Program::parse(RULE, tiny, sizeof tiny);
    CHECK(small.status() == MICROJET_ERR_NO_MEMORY);

    // A run on a program that didn't load can't start.
    microjet::Run run(bad, g_arena);
    CHECK(run.status() != MICROJET_OK);
    CHECK(std::strcmp(microjet::status_name(MICROJET_OK), "ok") == 0);
}

static int shout(void*, const char* args, std::size_t len, char* result, std::size_t size) {
    // args is ["text"]: answer with the same string plus "!".
    if (len < 4 || len > size) return -1;
    std::memcpy(result, args + 1, len - 3);
    std::memcpy(result + len - 3, "!\"", 3);
    return 0;
}

static void test_functions_and_evaluate() {
    static const microjet::Function functions[] = {{"shout", "string -> string", shout, nullptr}};
    auto rules = microjet::Program::parse(R"j({"jet": "0.1", "inputs": {"name": "string"}, "steps": {"msg": "name.shout()"}, "outputs": ["msg"]})j",
                                          g_buf, functions, 1);
    CHECK(rules.ok());
    char out[128];
    CHECK(microjet::evaluate(rules, R"j({"name": "hi"})j", out) == MICROJET_OK);
    CHECK(std::string_view(out) == R"j({"msg":"hi!"})j");
    CHECK(microjet::evaluate(rules, R"j({})j", out) != MICROJET_OK);
}

int main() {
    test_typed();
    test_problems();
    test_functions_and_evaluate();
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("wrapper tests passed\n");
    return 0;
}
