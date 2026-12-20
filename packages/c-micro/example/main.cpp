#include <microjet/microjet.hpp>

#include <cstdio>
#include <cstdlib>

static constexpr const char* RULE = R"({
    "jet": "0.1",
    "inputs": { "total": "int" },
    "steps": { "free": "total >= 500" },
    "outputs": ["free"]
})";

// One rule in a fixed buffer.
static unsigned char buf[4096];

static bool fixed_buffer() {
    auto rules = microjet::parse(RULE, buf);
    if (!rules) {
        std::printf("%s\n", rules.problem().message);
        return false;
    }
    microjet::Run run(rules);
    run.set("total", 650);
    char out[64];
    if (run.eval() != MICROJET_OK || run.outputs_json(out) != MICROJET_OK) return false;
    std::printf("%s\n", out);
    return run.get_bool("free").value_or(false);
}

// Rules from a pool: here the C heap, on a device a k_heap or a FreeRTOS heap.
struct Heap {
    void* allocate(std::size_t size) { return std::malloc(size); }
    void deallocate(void* ptr) { std::free(ptr); }
};

static bool pool() {
    using Rules = microjet::Program<Heap>;
    Rules rules = Rules::parse(RULE);
    if (!rules) return false;
    microjet::Run run(rules);
    run.set("total", 120);
    return run.eval() == MICROJET_OK && !run.get_bool("free").value_or(true);
}

int main() { return fixed_buffer() && pool() ? 0 : 1; }
