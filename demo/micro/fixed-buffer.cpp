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

// One buffer holds the program and the room to evaluate it. No malloc.
static unsigned char buf[8192];

int main() {
    // Load once: parses and type-checks the rule into buf.
    const auto rules = microjet::parse(read_file("shipping.jet.json"), buf);
    if (!rules) return 1;   // see Handle errors

    // Evaluate as often as you like, in the part of buf the program leaves free.
    microjet::Run run(rules);
    const std::string basket = R"([{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}])";
    char out[128];

    run.set_json(R"({"country": "SE", "orders": )" + basket + "}");
    run.eval();
    run.outputs_json(out);
    std::puts(out);   // {"fee":39,"total":271}

    run.reset();      // new string and list inputs: free the old ones first
    run.set_json(R"({"country": "US", "is_member": true, "orders": )" + basket + "}");
    run.eval();
    run.outputs_json(out);
    std::puts(out);   // {"fee":0,"total":271}
}
