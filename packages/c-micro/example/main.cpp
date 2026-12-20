#include <microjet/microjet.hpp>

#include <cstdio>

static unsigned char program_buf[1024], scratch[4096], arena[512];

int main() {
    auto rules = microjet::Program::parse(R"({
        "jet": "0.1",
        "inputs": { "total": "int" },
        "steps": { "free": "total >= 500" },
        "outputs": ["free"]
    })", program_buf, scratch);
    if (!rules) {
        std::printf("%s\n", rules.problem().message);
        return 1;
    }
    microjet::Run run(rules, arena);
    run.set("total", 650);
    char out[64];
    if (run.eval() != MICROJET_OK || run.outputs_json(out) != MICROJET_OK) return 1;
    std::printf("%s\n", out);
    return run.get_bool("free").value_or(false) ? 0 : 1;
}
