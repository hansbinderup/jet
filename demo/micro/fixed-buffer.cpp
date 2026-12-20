#include <zephyr/kernel.h>
#include <microjet/microjet.hpp>

// The rule as text: built in here (generate_inc_file_for_target in CMake), or received over the air.
static const char shipping_rule[] = {
#include "rules/shipping.jet.json.inc"
};

// One buffer holds the program and the room to evaluate it. No malloc.
static unsigned char buf[6144];

static void evaluate(microjet::Run& run, std::string_view inputs) {
    char out[64];
    run.reset();   // new string and list inputs: free the old ones first
    run.set_json(inputs);
    if (run.eval() == MICROJET_OK && run.outputs_json(out) == MICROJET_OK) printk("%s\n", out);
}

int main() {
    // Load once: parses and type-checks the rule into buf.
    const auto rules = microjet::parse({shipping_rule, sizeof shipping_rule}, buf);
    if (!rules) return -1;   // see Handle errors

    // Evaluate as often as you like, in the part of buf the program leaves free.
    microjet::Run run(rules);
    evaluate(run, R"({"country": "SE", "orders": [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]})");
    // {"fee":39,"total":271}
    evaluate(run, R"({"country": "US", "is_member": true, "orders": [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]})");
    // {"fee":0,"total":271}
    return 0;
}
