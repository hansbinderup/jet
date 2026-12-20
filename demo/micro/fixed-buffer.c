#define MICROJET_IMPLEMENTATION   /* in exactly one .c file */
#include "microjet.h"

#include <stdio.h>
#include <string.h>

static size_t read_file(const char* path, char* text, size_t size) {   /* on a device, the rule arrives over the air */
    FILE* f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, size - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    return n;
}

/* One buffer holds the program and the room to evaluate it. No malloc. */
static unsigned char buf[8192];
static char text[2048];

static void evaluate(microjet_run* run, const char* inputs) {
    char out[128];
    microjet_reset(run);   /* new string and list inputs: free the old ones first */
    microjet_set_inputs_json(run, inputs, strlen(inputs));
    if (microjet_eval(run) == MICROJET_OK && microjet_get_outputs_json(run, out, sizeof out, NULL) == MICROJET_OK) puts(out);
}

int main(void) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;

    /* Load once: parses and type-checks the rule into buf. */
    size_t len = read_file("shipping.jet.json", text, sizeof text);
    if (microjet_load_json(&prog, text, len, buf, sizeof buf, &problem) != MICROJET_OK) return 1;   /* see Handle errors */

    /* Evaluate as often as you like, in the part of buf the program leaves free. */
    microjet_begin(&run, &prog);
    evaluate(&run, "{\"country\": \"SE\", \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}");
    /* {"fee":39,"total":271} */
    evaluate(&run, "{\"country\": \"US\", \"is_member\": true, \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}");
    /* {"fee":0,"total":271} */
    return 0;
}
