#include <zephyr/kernel.h>
#include <microjet/microjet.h>
#include <string.h>

/* The rule as text: built in here (generate_inc_file_for_target in CMake), or received over the air. */
static const char shipping_rule[] = {
#include "rules/shipping.jet.json.inc"
};

/* One buffer holds the program and the room to evaluate it. No malloc. */
static unsigned char buf[6144];

static microjet_program prog;
static microjet_run run;

static void evaluate(const char* inputs) {
    char out[64];
    microjet_reset(&run);   /* new string and list inputs: free the old ones first */
    microjet_set_inputs_json(&run, inputs, strlen(inputs));
    if (microjet_eval(&run) == MICROJET_OK && microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK) {
        printk("%s\n", out);
    }
}

int main(void) {
    microjet_problem problem;

    /* Load once: parses and type-checks the rule into buf. */
    if (microjet_load_json(&prog, shipping_rule, sizeof shipping_rule, buf, sizeof buf, &problem) != MICROJET_OK) {
        return -1;   /* see Handle errors */
    }

    /* Evaluate as often as you like, in the part of buf the program leaves free. */
    microjet_begin(&run, &prog);
    evaluate("{\"country\": \"SE\", \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}");
    /* {"fee":39,"total":271} */
    evaluate("{\"country\": \"US\", \"is_member\": true, \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}");
    /* {"fee":0,"total":271} */
    return 0;
}
