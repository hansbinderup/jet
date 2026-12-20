#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <microjet/microjet.hpp>

std::string read_file(const char* path) {   // on a device, the rule arrives over the air
    std::ifstream file{path};
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

static unsigned char buf[8192];
static unsigned char spare[8192];

int main() {
    // A load error: the rule is wrong. Reject it and keep running the version you have.
    const auto broken = microjet::parse(read_file("typo.jet.json"), spare);
    if (!broken) {
        char why[200];
        broken.describe(why, sizeof why);
        std::printf("rejected: %s\n", why);   // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A runtime error: these inputs are wrong. The program is fine for the next call.
    const auto rules = microjet::parse(read_file("split.jet.json"), buf);
    microjet::Run run(rules);
    char out[64];
    run.set("bill", 100);
    run.set("people", 4);
    if (run.eval() == MICROJET_OK && run.outputs_json(out) == MICROJET_OK) std::puts(out);   // {"share":25}

    run.set("people", 0);
    if (run.eval() != MICROJET_OK) std::printf("failed: %s\n", run.error());   // failed: division by zero
}
