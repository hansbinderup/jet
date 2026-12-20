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

static unsigned char buf[8192];
static char text[2048];

int main(void) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    char out[64];
    size_t len;

    /* A load error: the rule is wrong. Reject it and keep running the version you have. */
    len = read_file("typo.jet.json", text, sizeof text);
    if (microjet_load_json(&prog, text, len, buf, sizeof buf, &problem) != MICROJET_OK) {
        char why[200];
        microjet_problem_format(&problem, why, sizeof why);
        printf("rejected: %s\n", why); /* rejected: steps.fee, column 4: unknown name 'totl' */
    }

    /* A runtime error: these inputs are wrong. The program is fine for the next call. */
    len = read_file("split.jet.json", text, sizeof text);
    if (microjet_load_json(&prog, text, len, buf, sizeof buf, &problem) != MICROJET_OK) return 1;
    microjet_begin(&run, &prog);
    microjet_set_int(&run, microjet_input_index(&prog, "bill"), 100);
    microjet_set_int(&run, microjet_input_index(&prog, "people"), 4);
    if (microjet_eval(&run) == MICROJET_OK && microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK) puts(out); /* {"share":25} */

    microjet_set_int(&run, microjet_input_index(&prog, "people"), 0);
    if (microjet_eval(&run) != MICROJET_OK) printf("failed: %s\n", microjet_run_error(&run)); /* failed: division by zero */
    return 0;
}
