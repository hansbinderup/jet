#include <zephyr/kernel.h>
#include <microjet/microjet.h>

static const char typo_rule[] = {
#include "rules/typo.jet.json.inc"
};
static const char split_rule[] = {
#include "rules/split.jet.json.inc"
};

static unsigned char buf[2048];
static unsigned char spare[4096];
static microjet_program prog, broken;
static microjet_run run;

int main(void) {
    microjet_problem problem;
    char out[64];

    /* A load error: the rule is wrong. Reject it and keep running the version you have. */
    if (microjet_load_json(&broken, typo_rule, sizeof typo_rule, spare, sizeof spare, &problem) != MICROJET_OK) {
        char why[200];
        microjet_problem_format(&problem, why, sizeof why);
        printk("rejected: %s\n", why);   /* rejected: steps.fee, column 4: unknown name 'totl' */
    }

    /* A runtime error: these inputs are wrong. The program is fine for the next call. */
    if (microjet_load_json(&prog, split_rule, sizeof split_rule, buf, sizeof buf, &problem) != MICROJET_OK) return -1;
    microjet_begin(&run, &prog);
    microjet_set_int(&run, microjet_input_index(&prog, "bill"), 100);
    microjet_set_int(&run, microjet_input_index(&prog, "people"), 4);
    if (microjet_eval(&run) == MICROJET_OK && microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK) {
        printk("%s\n", out);   /* {"share":25} */
    }

    microjet_set_int(&run, microjet_input_index(&prog, "people"), 0);
    if (microjet_eval(&run) != MICROJET_OK) printk("failed: %s\n", microjet_run_error(&run));   /* failed: division by zero */
    return 0;
}
