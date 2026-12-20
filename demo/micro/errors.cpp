#include <zephyr/kernel.h>
#include <microjet/microjet.hpp>

static const char typo_rule[] = {
#include "rules/typo.jet.json.inc"
};
static const char split_rule[] = {
#include "rules/split.jet.json.inc"
};

static unsigned char buf[2048];
static unsigned char spare[4096];

int main() {
    // A load error: the rule is wrong. Reject it and keep running the version you have.
    const auto broken = microjet::parse({typo_rule, sizeof typo_rule}, spare);
    if (!broken) {
        char why[200];
        broken.describe(why, sizeof why);
        printk("rejected: %s\n", why);   // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A runtime error: these inputs are wrong. The program is fine for the next call.
    const auto rules = microjet::parse({split_rule, sizeof split_rule}, buf);
    if (!rules) return -1;
    microjet::Run run(rules);
    char out[64];
    run.set("bill", 100);
    run.set("people", 4);
    if (run.eval() == MICROJET_OK && run.outputs_json(out) == MICROJET_OK) printk("%s\n", out);   // {"share":25}

    run.set("people", 0);
    if (run.eval() != MICROJET_OK) printk("failed: %s\n", run.error());   // failed: division by zero
    return 0;
}
