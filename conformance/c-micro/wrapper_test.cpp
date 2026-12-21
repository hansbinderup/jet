// Tests the C++ wrapper, microjet.hpp. Built with -fno-exceptions -fno-rtti, as on a microcontroller.
#include <microjet.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>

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
    auto rules = microjet::parse(RULE, g_buf);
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
    auto bad = microjet::parse(R"j({"jet": "0.1", "inputs": {"a": "int"}, "steps": {"b": "a + c"}, "outputs": ["b"]})j", g_buf);
    CHECK(!bad);
    CHECK(bad.status() == MICROJET_ERR_LOAD);
    CHECK(std::strcmp(bad.problem().code, "unknown_name") == 0);
    char line[256];
    CHECK(bad.describe(line, sizeof line) > 0);
    CHECK(std::strstr(line, "'c'") != nullptr);

    unsigned char tiny[16];
    auto small = microjet::parse(RULE, tiny, sizeof tiny);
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
    auto rules = microjet::parse(R"j({"jet": "0.1", "inputs": {"name": "string"}, "steps": {"msg": "name.shout()"}, "outputs": ["msg"]})j",
                                          g_buf, functions, 1);
    CHECK(rules.ok());
    char out[128];
    CHECK(microjet::evaluate(rules, R"j({"name": "hi"})j", out) == MICROJET_OK);
    CHECK(std::string_view(out) == R"j({"msg":"hi!"})j");
    CHECK(microjet::evaluate(rules, R"j({})j", out) != MICROJET_OK);
}

#if MICROJET_ALLOCATOR
// A pool with state, passed by reference; and one without, made as needed.
struct CountingPool {
    std::size_t live = 0, blocks = 0;
    void* allocate(std::size_t n) {
        auto* p = static_cast<std::size_t*>(std::malloc(n + 16));
        if (!p) return nullptr;
        *p = n;
        live += n;
        ++blocks;
        return reinterpret_cast<unsigned char*>(p) + 16;
    }
    void deallocate(void* ptr) {
        auto* p = reinterpret_cast<std::size_t*>(static_cast<unsigned char*>(ptr) - 16);
        live -= *p;
        --blocks;
        std::free(p);
    }
};
struct GlobalHeap {
    void* allocate(std::size_t n) { return pool_of().allocate(n); }
    void deallocate(void* p) { pool_of().deallocate(p); }
    static CountingPool& pool_of() {
        static CountingPool pool;
        return pool;
    }
};

static void test_allocators() {
    CountingPool pool;
    {
        using Rules = microjet::Program<CountingPool>;
        Rules rules = Rules::parse(RULE, pool);
        CHECK(rules.ok());
        CHECK(pool.blocks == 1);
        // runs take chunks from the pool; several at once, each freed when it goes
        microjet::Run a(rules), b(rules);
        CHECK(a.set("temp", 30) == MICROJET_OK && a.set("room", "attic") == MICROJET_OK && a.eval() == MICROJET_OK);
        CHECK(b.set("temp", 18) == MICROJET_OK && b.eval() == MICROJET_OK);
        CHECK(a.get_string("label").value_or("") == "ATTIC 3");
        CHECK(b.get_int("level").value_or(-1) == 0);
        CHECK(pool.blocks >= 3);
        // moving keeps one owner
        microjet::Run c(std::move(a));
        CHECK(c.get_string("label").value_or("") == "ATTIC 3");
        Rules moved = std::move(rules);
        CHECK(moved.ok() && !rules.ok());
        char out[128];
        CHECK(microjet::evaluate(moved, R"j({"temp": 22})j", out) == MICROJET_OK);
        CHECK(std::string_view(out) == R"j({"level":2,"hot":false,"label":"HALL 2"})j");
    }
    CHECK(pool.live == 0 && pool.blocks == 0);

    // a stateless allocator: no instance to pass
    {
        using Rules = microjet::Program<GlobalHeap>;
        auto rules = Rules::parse(RULE);
        CHECK(rules.ok());
        microjet::Run run(rules);
        CHECK(run.set("temp", 26.0) == MICROJET_OK && run.eval() == MICROJET_OK);
        CHECK(run.get_bool("hot").value_or(false));
        CHECK(GlobalHeap::pool_of().live > 0);
    }
    CHECK(GlobalHeap::pool_of().live == 0);

    // a cap the rule doesn't fit in
    {
        auto rules = microjet::Program<CountingPool>::parse(RULE, pool, nullptr, 0, 256);
        CHECK(rules.status() == MICROJET_ERR_NO_MEMORY);
        CHECK(std::strcmp(rules.problem().path, "allocator") == 0);
    }
    CHECK(pool.live == 0);

#if MICROJET_PMR
    {
        std::pmr::monotonic_buffer_resource resource;
        microjet::Pmr pmr(&resource);
        auto rules = microjet::Program<microjet::Pmr>::parse(RULE, pmr);
        CHECK(rules.ok());
        microjet::Run run(rules);
        CHECK(run.set("temp", 20) == MICROJET_OK && run.eval() == MICROJET_OK);
        CHECK(run.get_int("level").value_or(-1) == 1);
    }
#endif
}
#endif

#if MICROJET_BYTECODE
static void test_bytecode() {
    static unsigned char scratch[20480], code[4096], loaded[8192];
    microjet::Problem problem{};
    const auto len = microjet::compile(RULE, code, sizeof code, scratch, sizeof scratch, &problem);
    CHECK(len.ok());
    CHECK(std::memcmp(code, "JETB", 4) == 0);
    std::uint64_t hash = 0;
    for (int i = 7; i >= 0; --i) hash = hash << 8 | code[12 + i];
    CHECK(hash == microjet_source_hash(RULE.data(), RULE.size()));
    CHECK(microjet::is_bytecode(code, *len));
    CHECK(!microjet::is_bytecode(RULE.data(), RULE.size()));
    CHECK(microjet::bytecode_hash(code, *len).value_or(0) == hash);
    CHECK(!microjet::bytecode_hash(RULE.data(), RULE.size()).ok());
    {
        // load_any takes either.
        auto a = microjet::load_any(code, *len, loaded);
        CHECK(a.ok() && a.input("limit") == 2);
        auto b = microjet::load_any(RULE.data(), RULE.size(), loaded);
        CHECK(b.ok() && b.input("limit") == 2);
    }

    auto rules = microjet::from_bytecode(code, *len, loaded);
    CHECK(rules.ok());
    CHECK(rules.input("limit") == 2);
    microjet::Run run(rules);
    CHECK(run.set("temp", 22.0) == MICROJET_OK);
    CHECK(run.set("room", "kitchen") == MICROJET_OK);
    CHECK(run.eval() == MICROJET_OK);
    CHECK(run.get_int("level").value_or(-1) == 2);
    CHECK(run.get_string("label").value_or("") == "KITCHEN 2");

    // Too small an output says how much it needs; damaged bytecode doesn't load.
    CHECK(microjet::compile(RULE, code, 8, scratch, sizeof scratch).status() == MICROJET_ERR_NO_MEMORY);
    // Host functions: compiled by name and signature, then the device's own are checked against them.
    static constexpr std::string_view CALLS = R"j({"jet": "0.1", "inputs": {"x": "int"}, "steps": {"y": "x.twice()"}, "outputs": ["y"]})j";
    auto twice = [](void*, const char* args, std::size_t, char* out, std::size_t size) -> int {
        long v = std::strtol(args + 1, nullptr, 10);
        std::snprintf(out, size, "%ld", v * 2);
        return 0;
    };
    const microjet::Function fns[] = {{"twice", "int -> int", twice, nullptr}};
    const microjet::Function other[] = {{"twice", "int -> double", twice, nullptr}};
    const auto host_len = microjet::compile(CALLS, code, sizeof code, scratch, sizeof scratch, &problem, fns, 1);
    CHECK(host_len.ok());
    {
        auto calls = microjet::from_bytecode(code, *host_len, loaded, fns, 1);
        CHECK(calls.ok());
        microjet::Run r(calls);
        CHECK(r.set("x", 21) == MICROJET_OK);
        CHECK(r.eval() == MICROJET_OK);
        CHECK(r.get_int("y").value_or(0) == 42);
    }
    auto missing = microjet::from_bytecode(code, *host_len, loaded);
    CHECK(missing.status() == MICROJET_ERR_LOAD && std::strcmp(missing.problem().code, "invalid_function") == 0);
    auto changed = microjet::from_bytecode(code, *host_len, loaded, other, 1);
    CHECK(changed.status() == MICROJET_ERR_LOAD && std::strcmp(changed.problem().code, "invalid_function") == 0);

    CHECK(microjet::compile(RULE, code, sizeof code, scratch, sizeof scratch).ok());
    code[4] = 99;
    CHECK(microjet::from_bytecode(code, *len, loaded).status() == MICROJET_ERR_LOAD);
    CHECK(microjet::from_bytecode(code, 10, loaded).status() == MICROJET_ERR_LOAD);
}
#endif

int main() {
    test_typed();
#if MICROJET_BYTECODE
    test_bytecode();
#endif
    test_problems();
    test_functions_and_evaluate();
#if MICROJET_ALLOCATOR
    test_allocators();
#endif
    if (failures) {
        std::printf("%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("wrapper tests passed\n");
    return 0;
}
