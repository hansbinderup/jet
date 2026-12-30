/* Tests micro-jet's C API beyond the shared conformance cases: typed inputs and outputs, defaults,
 * buffers that are too small, and that loading and evaluating fit in a small stack. */
#include <microjet.h>

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MICROJET_TEST_STACK
#define MICROJET_TEST_STACK (32 * 1024)
#endif

static int failures = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            ++failures;                                                \
        }                                                              \
    } while (0)

static unsigned char buf[20480], arena[1024];

static const char* const RULE =
    "{\"jet\": \"1\","
    " \"inputs\": {\"temp\": \"double\", \"boost\": \"bool = false\", \"limit\": \"int = 3\"},"
    " \"steps\": {"
    "   \"level\": \"if boost then limit else clamp(round((temp - 18) / 2), 0, limit)\","
    "   \"hot\": \"temp >= 26 || level == limit\""
    " },"
    " \"outputs\": [\"level\", \"hot\"]}";

static void test_typed(void) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    int64_t level = -1;
    int hot = -1;
    char out[64];
    size_t len = 0;
    int temp, boost, lvl, h;

    CHECK(microjet_load_json(&prog, RULE, strlen(RULE), buf, sizeof buf, &problem) == MICROJET_OK);
    temp = microjet_input_index(&prog, "temp");
    boost = microjet_input_index(&prog, "boost");
    lvl = microjet_output_index(&prog, "level");
    h = microjet_output_index(&prog, "hot");
    CHECK(temp >= 0 && boost >= 0 && lvl >= 0 && h >= 0);
    CHECK(microjet_input_index(&prog, "nope") == -1);
    CHECK(microjet_input_type(&prog, temp) == MICROJET_TYPE_DOUBLE);
    CHECK(microjet_output_type(&prog, lvl) == MICROJET_TYPE_INT);
    CHECK(microjet_program_size(&prog) > 0 && microjet_program_size(&prog) < sizeof buf);

    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT);
    CHECK(strstr(microjet_run_error(&run), "temp") != NULL);

    CHECK(microjet_set_double(&run, temp, 22.5) == MICROJET_OK);
    CHECK(microjet_set_int(&run, boost, 1) == MICROJET_ERR_TYPE); /* boost is a bool */
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_int(&run, lvl, &level) == MICROJET_OK && level == 2);
    CHECK(microjet_get_bool(&run, h, &hot) == MICROJET_OK && hot == 0);
    CHECK(microjet_get_outputs_json(&run, out, sizeof out, &len) == MICROJET_OK);
    CHECK(strcmp(out, "{\"level\":2,\"hot\":false}") == 0);
    CHECK(microjet_get_outputs_json(&run, out, 5, &len) == MICROJET_ERR_NO_MEMORY && len == strlen("{\"level\":2,\"hot\":false}"));

    /* the same run again with other inputs; an int is fine for a double input */
    CHECK(microjet_set_int(&run, temp, 30) == MICROJET_OK);
    CHECK(microjet_set_bool(&run, boost, 1) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_int(&run, lvl, &level) == MICROJET_OK && level == 3);
    CHECK(microjet_get_bool(&run, h, &hot) == MICROJET_OK && hot == 1);
    {
        double d = 0;
        CHECK(microjet_get_double(&run, lvl, &d) == MICROJET_OK && d == 3.0);
    }
    CHECK(microjet_set_inputs_json(&run, "{\"temp\": \"warm\"}", 16) == MICROJET_ERR_INPUT);
    CHECK(microjet_set_inputs_json(&run, "{\"temp\": ", 9) == MICROJET_ERR_INPUT);
    CHECK(microjet_set_inputs_json(&run, "{\"t\\u0065mp\": 18, \"other\": [1, {\"x\": null}]}", 44) == MICROJET_OK);
    CHECK(microjet_set_bool(&run, boost, 0) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_int(&run, lvl, &level) == MICROJET_OK && level == 0);
}

static void test_buffers(void) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    static unsigned char tiny[64];
    size_t n, smallest = 0;
    CHECK(microjet_load_json(&prog, RULE, strlen(RULE), tiny, sizeof tiny, &problem) == MICROJET_ERR_NO_MEMORY);
    CHECK(strcmp(problem.path, "buffer") == 0);
    CHECK(microjet_load_json(&prog, RULE, strlen(RULE), NULL, 0, &problem) == MICROJET_ERR_NO_MEMORY);
    /* every buffer size either loads or reports that it is too small, and never writes past it */
    for (n = 0; n <= sizeof buf && !smallest; n += 8) {
        microjet_status s = microjet_load_json(&prog, RULE, strlen(RULE), buf, n, &problem);
        CHECK(s == MICROJET_OK || s == MICROJET_ERR_NO_MEMORY);
        if (s == MICROJET_OK) smallest = n;
    }
    CHECK(smallest > 0 && microjet_program_size(&prog) < smallest);
    /* the space the smallest buffer leaves is too small to run in: that fails cleanly */
    {
        microjet_status s = microjet_begin(&run, &prog);
        CHECK(s == MICROJET_OK || s == MICROJET_ERR_NO_MEMORY);
    }
    CHECK(microjet_load_json(&prog, RULE, strlen(RULE), buf, sizeof buf, &problem) == MICROJET_OK);
    CHECK(microjet_begin_in(&run, &prog, tiny, 8) == MICROJET_ERR_NO_MEMORY);
    CHECK(microjet_begin_in(&run, &prog, arena, microjet_run_size(&prog)) == MICROJET_OK);
    /* a run in the program's own buffer */
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK((unsigned char*)run.arena_ > buf && (unsigned char*)run.arena_ + run.arena_size_ == buf + sizeof buf);
}

static void test_problems(void) {
    microjet_program prog;
    microjet_problem problem;
    char text[256];
    const char* rule = "{\"jet\": \"1\", \"inputs\": {\"qty\": \"int\"}, \"steps\": {\"total\": \"1 +\\n qtyy * 2\"}, \"outputs\": [\"total\"]}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "unknown_name") == 0);
    CHECK(strcmp(problem.path, "steps.total") == 0);
    CHECK(problem.line == 2 && problem.column == 2);
    CHECK(strcmp(problem.hint, "did you mean 'qty'?") == 0);
    microjet_problem_format(&problem, text, sizeof text);
    CHECK(strcmp(text, "steps.total, line 2, column 2: unknown name 'qtyy'") == 0);

    rule = "{\"jet\": \"1\", \"inputs\": {\"j\": \"json\"}, \"steps\": {\"a\": \"j\"}, \"outputs\": [\"a\"]}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "unsupported") == 0);
}

static void test_records(void) {
    const char* rule =
        "{\"jet\": \"1\","
        " \"types\": {\"Point\": {\"x\": \"double\", \"y\": \"double\"}, \"Box\": {\"min\": \"Point\", \"max\": \"Point\", \"tag\": \"int\"}},"
        " \"inputs\": {\"box\": \"Box\", \"wide\": \"bool = false\"},"
        " \"steps\": {\"width\": \"box.max.x - box.min.x\", \"corner\": \"if wide then box.max else box.min\"},"
        " \"outputs\": [\"width\", \"corner\", \"box\"]}";
    static const char* const inputs = "{\"box\": {\"tag\": 7, \"min\": {\"x\": 1, \"y\": 2}, \"max\": {\"y\": 5.5, \"x\": 4}}}";
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    char out[256];
    double d = 0;
    microjet_type type = MICROJET_TYPE_NONE;
    int box, minx, tag, corner;

    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_OK);
    box = microjet_input_index(&prog, "box");
    CHECK(microjet_input_type(&prog, box) == MICROJET_TYPE_RECORD);
    CHECK(microjet_evaluate_json(&prog, inputs, strlen(inputs), out, sizeof out) == MICROJET_OK);
    CHECK(strcmp(out, "{\"width\":3,\"corner\":{\"x\":1,\"y\":2},"
                      "\"box\":{\"min\":{\"x\":1,\"y\":2},\"max\":{\"x\":4,\"y\":5.5},\"tag\":7}}") == 0);

    /* the same with typed field setters and getters */
    minx = microjet_input_field(&prog, box, "min.x", &type);
    CHECK(minx >= 0 && type == MICROJET_TYPE_DOUBLE);
    tag = microjet_input_field(&prog, box, "tag", &type);
    CHECK(tag >= 0 && type == MICROJET_TYPE_INT);
    CHECK(microjet_input_field(&prog, box, "min", NULL) == -1);
    CHECK(microjet_input_field(&prog, box, "min.z", NULL) == -1);
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_set_field_int(&run, box, minx, 10) == MICROJET_OK);
    CHECK(microjet_set_field_double(&run, box, microjet_input_field(&prog, box, "max.x", NULL), 12.5) == MICROJET_OK);
    CHECK(microjet_set_field_double(&run, box, microjet_input_field(&prog, box, "min.y", NULL), 0) == MICROJET_OK);
    CHECK(microjet_set_field_double(&run, box, microjet_input_field(&prog, box, "max.y", NULL), 0) == MICROJET_OK);
    CHECK(microjet_set_field_double(&run, box, tag, 1.5) == MICROJET_ERR_TYPE);
    CHECK(microjet_set_field_int(&run, box, tag, 1) == MICROJET_OK);
    CHECK(microjet_set_bool(&run, microjet_input_index(&prog, "wide"), 1) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_double(&run, microjet_output_index(&prog, "width"), &d) == MICROJET_OK && d == 2.5);
    corner = microjet_output_index(&prog, "corner");
    CHECK(microjet_get_field_double(&run, corner, microjet_output_field(&prog, corner, "x", NULL), &d) == MICROJET_OK && d == 12.5);

    /* a whole record, then one field of it: the others stay */
    CHECK(microjet_set_inputs_json(&run, inputs, strlen(inputs)) == MICROJET_OK);
    CHECK(microjet_get_double(&run, 0, &d) == MICROJET_ERR_NOT_EVALUATED);
    CHECK(strcmp(microjet_status_name(MICROJET_ERR_NOT_EVALUATED), "not evaluated") == 0);
    CHECK(microjet_set_field_int(&run, box, minx, 3) == MICROJET_OK && microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_double(&run, microjet_output_index(&prog, "width"), &d) == MICROJET_OK && d == 1);

    /* only some of the fields: an error that names the first one missing, until all are set */
    CHECK(microjet_reset(&run) == MICROJET_OK);
    CHECK(microjet_get_double(&run, 0, &d) == MICROJET_ERR_NOT_EVALUATED);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(&run), "missing input 'box'") == 0);
    CHECK(microjet_set_field_double(&run, box, tag, 1.5) == MICROJET_ERR_TYPE);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(&run), "missing input 'box'") == 0);
    CHECK(microjet_set_field_int(&run, box, minx, 1) == MICROJET_OK && microjet_set_field_int(&run, box, tag, 1) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(&run), "box.min: missing field 'y'") == 0);
    CHECK(microjet_get_double(&run, 0, &d) == MICROJET_ERR_NOT_EVALUATED);
    CHECK(microjet_set_field_int(&run, box, microjet_input_field(&prog, box, "min.y", NULL), 2) == MICROJET_OK);
    CHECK(microjet_set_field_int(&run, box, microjet_input_field(&prog, box, "max.x", NULL), 4) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(&run), "box.max: missing field 'y'") == 0);
    CHECK(microjet_set_field_int(&run, box, microjet_input_field(&prog, box, "max.y", NULL), 5) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);

    /* JSON that fails halfway forgets the fields set before it */
    CHECK(microjet_set_inputs_json(&run, "{\"box\": {\"tag\": 7}}", 19) == MICROJET_ERR_INPUT);
    CHECK(microjet_set_field_int(&run, box, minx, 1) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(&run), "box.min: missing field 'y'") == 0);

    /* bad data */
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_set_inputs_json(&run, "{\"box\": {\"tag\": 7, \"min\": {\"x\": 1}}}", strlen("{\"box\": {\"tag\": 7, \"min\": {\"x\": 1}}}")) == MICROJET_ERR_INPUT);
    CHECK(strcmp(microjet_run_error(&run), "box.min: missing field 'y'") == 0);
    CHECK(microjet_set_inputs_json(&run, "{\"box\": {\"tag\": true}}", strlen("{\"box\": {\"tag\": true}}")) == MICROJET_ERR_INPUT);
    CHECK(strcmp(microjet_run_error(&run), "box: missing field 'min'") == 0);
    CHECK(microjet_set_inputs_json(&run, "{\"box\": null}", strlen("{\"box\": null}")) == MICROJET_ERR_INPUT);
    CHECK(strcmp(microjet_run_error(&run), "box: expected Box") == 0);

    /* problems */
    rule = "{\"jet\": \"1\", \"types\": {\"A\": {\"b\": \"B\"}, \"B\": {\"a\": \"A\"}}, \"steps\": {\"s\": \"1\"}, \"outputs\": []}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.message, "record cycle: A -> B -> A") == 0 && strcmp(problem.path, "types.A") == 0);
    rule = "{\"jet\": \"1\", \"types\": {\"P\": {\"x\": \"int\"}}, \"inputs\": {\"p\": \"P\"}, \"steps\": {\"s\": \"p.xx\"}, \"outputs\": []}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.message, "P has no field 'xx'") == 0 && strcmp(problem.hint, "did you mean 'x'?") == 0);
    rule = "{\"jet\": \"1\", \"types\": {\"P\": {\"x\": \"int\"}}, \"inputs\": {\"p\": \"Pp\"}, \"steps\": {\"s\": \"1\"}, \"outputs\": []}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "unknown_type") == 0 && strcmp(problem.hint, "did you mean 'P'?") == 0);
}

static void test_lists(void) {
    const char* rule =
        "{\"jet\": \"1\", \"types\": {\"P\": {\"x\": \"int\", \"tags\": \"list<int>\"}},"
        " \"inputs\": {\"ps\": \"list<P>\", \"n\": \"int = 2\"},"
        " \"steps\": {\"big\": \"ps.filter(p => p.x > n).map(p => p.tags.sum())\", \"all\": \"ps.map(p => p.tags).sort_by(t => t.size())\"},"
        " \"outputs\": [\"big\", \"all\"]}";
    static const char* const inputs = "{\"ps\": [{\"x\": 1, \"tags\": [1, 2, 3]}, {\"x\": 5, \"tags\": [4]}, {\"x\": 9, \"tags\": []}]}";
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    char out[256];
    size_t used;
    int k;

    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_OK);
    CHECK(microjet_input_type(&prog, microjet_input_index(&prog, "ps")) == MICROJET_TYPE_LIST);
    CHECK(microjet_output_type(&prog, microjet_output_index(&prog, "big")) == MICROJET_TYPE_LIST);
    CHECK(microjet_evaluate_json(&prog, inputs, strlen(inputs), out, sizeof out) == MICROJET_OK);
    CHECK(strcmp(out, "{\"big\":[4,0],\"all\":[[],[4],[1,2,3]]}") == 0);

    /* lists come in as JSON; the typed setters refuse them */
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_set_int(&run, microjet_input_index(&prog, "ps"), 1) == MICROJET_ERR_TYPE);
    CHECK(strcmp(microjet_run_error(&run), "ps: expected list<P>") == 0);

    /* evaluating again on the same run takes no more of the arena */
    CHECK(microjet_set_inputs_json(&run, inputs, strlen(inputs)) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    used = run.arena_used_;
    for (k = 0; k < 5; ++k) CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(run.arena_used_ == used);

    /* an arena too small for the lists is an error, never an overrun */
    {
        microjet_status s = microjet_begin_in(&run, &prog, arena, 300);
        if (s == MICROJET_OK) s = microjet_set_inputs_json(&run, inputs, strlen(inputs));
        if (s == MICROJET_OK) s = microjet_eval(&run);
        CHECK(s == MICROJET_ERR_NO_MEMORY);
    }

    /* lambda problems */
    rule = "{\"jet\": \"1\", \"inputs\": {\"xs\": \"list<int>\"}, \"steps\": {\"a\": \"xs.map(xs => 1)\"}, \"outputs\": []}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "shadowing") == 0 && problem.column == 8);
    rule = "{\"jet\": \"1\", \"inputs\": {\"xs\": \"list<int>\"}, \"steps\": {\"a\": \"xs.filter(x => x + 1)\"}, \"outputs\": []}";
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.message, "'filter' needs a lambda returning bool, got int") == 0);
}

/* A host function: "int, int -> int", the arguments arrive as a JSON array. */
static int add_host(void* user, const char* args, size_t len, char* result, size_t size) {
    long a = 0, b = 0;
    (void)len;
    ++*(int*)user;
    if (sscanf(args, "[%ld,%ld]", &a, &b) != 2) {
        snprintf(result, size, "bad arguments %s", args);
        return 1;
    }
    if (a < 0) {
        snprintf(result, size, "negative");
        return 1;
    }
    snprintf(result, size, "%ld", a + b);
    return 0;
}

static void test_strings_and_hosts(void) {
    const char* rule =
        "{\"jet\": \"1\", \"inputs\": {\"name\": \"string\", \"n\": \"int\"},"
        " \"steps\": {\"hi\": \"'Hi ' + name.trim().upper() + '!'\", \"sum\": \"n.plus(2)\", \"s\": \"n.plus(1).string()\"},"
        " \"outputs\": [\"hi\", \"sum\", \"s\"]}";
    int calls = 0;
    microjet_function fns[1];
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    const char* text = NULL;
    size_t len = 0;
    int64_t i = 0;
    fns[0].name = "plus";
    fns[0].signature = "int, int -> int";
    fns[0].fn = add_host;
    fns[0].user = &calls;

    CHECK(microjet_load_json_with(&prog, rule, strlen(rule), fns, 1, buf, sizeof buf, &problem) == MICROJET_OK);
    CHECK(microjet_input_type(&prog, microjet_input_index(&prog, "name")) == MICROJET_TYPE_STRING);
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_set_string(&run, microjet_input_index(&prog, "name"), "  ada ", 6) == MICROJET_OK);
    CHECK(microjet_set_int(&run, microjet_input_index(&prog, "n"), 40) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_string(&run, microjet_output_index(&prog, "hi"), &text, &len) == MICROJET_OK && len == 7 && strcmp(text, "Hi ADA!") == 0);
    CHECK(microjet_get_int(&run, microjet_output_index(&prog, "sum"), &i) == MICROJET_OK && i == 42);
    CHECK(microjet_get_string(&run, microjet_output_index(&prog, "s"), &text, NULL) == MICROJET_OK && strcmp(text, "41") == 0);
    CHECK(calls == 2);

    /* a host function that fails fails the evaluation */
    CHECK(microjet_set_int(&run, microjet_input_index(&prog, "n"), -1) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_RUNTIME);
    CHECK(strcmp(microjet_run_error(&run), "plus() failed: negative") == 0);

    /* without the function, the rule does not load */
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "unknown_method") == 0);

    /* a bad registration */
    fns[0].signature = "int -> nope";
    CHECK(microjet_load_json_with(&prog, rule, strlen(rule), fns, 1, buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "invalid_function") == 0);
    CHECK(strcmp(problem.message, "function 'plus': unknown type 'nope'") == 0);
    fns[0].name = "size";
    fns[0].signature = "int -> int";
    CHECK(microjet_load_json_with(&prog, rule, strlen(rule), fns, 1, buf, sizeof buf, &problem) == MICROJET_ERR_LOAD);
    CHECK(strcmp(problem.code, "invalid_function") == 0);
}

/* A run fed new inputs forever stays inside a small arena. */
static void test_long_lived(void) {
    const char* rule =
        "{\"jet\": \"1\", \"inputs\": {\"name\": \"string\", \"xs\": \"list<int>\", \"n\": \"int\"},"
        " \"steps\": {\"hi\": \"name.upper() + n.string()\", \"ys\": \"xs.map(x => x * n)\"},"
        " \"outputs\": [\"hi\", \"ys\"]}";
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    char out[128], json[64], want[128];
    int k, name, n, ok = 1;
    CHECK(microjet_load_json(&prog, rule, strlen(rule), buf, sizeof buf, &problem) == MICROJET_OK);
    name = microjet_input_index(&prog, "name");
    n = microjet_input_index(&prog, "n");
    CHECK(microjet_begin_in(&run, &prog, arena, sizeof arena) == MICROJET_OK);

    /* a whole number is an int however long it is written */
    {
        const char* longest = "{\"name\": \"ada\", \"n\": 3.0000000000000000000000000000000000000000000000000000000000000000000000, \"xs\": [2]}";
        CHECK(microjet_set_inputs_json(&run, longest, strlen(longest)) == MICROJET_OK);
        CHECK(microjet_eval(&run) == MICROJET_OK);
        CHECK(microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, "{\"hi\":\"ADA3\",\"ys\":[6]}") == 0);
    }

    /* bool, int and double inputs, set again and again: nothing to free */
    CHECK(microjet_set_inputs_json(&run, "{\"name\": \"ada\", \"xs\": [1, 2, 3]}", 32) == MICROJET_OK);
    for (k = 0; k < 10000 && ok; ++k) {
        ok = microjet_set_int(&run, n, k) == MICROJET_OK && microjet_eval(&run) == MICROJET_OK;
        snprintf(want, sizeof want, "{\"hi\":\"ADA%d\",\"ys\":[%d,%d,%d]}", k, k, 2 * k, 3 * k);
        ok = ok && microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, want) == 0;
    }
    CHECK(ok);

    /* new strings and lists each round: reset first */
    for (k = 0; k < 10000 && ok; ++k) {
        int len = snprintf(json, sizeof json, "{\"xs\": [%d, %d], \"n\": 2}", k, k + 1);
        ok = microjet_reset(&run) == MICROJET_OK && microjet_set_string(&run, name, "bo", 2) == MICROJET_OK &&
             microjet_set_inputs_json(&run, json, (size_t)len) == MICROJET_OK && microjet_eval(&run) == MICROJET_OK;
        snprintf(want, sizeof want, "{\"hi\":\"BO2\",\"ys\":[%d,%d]}", 2 * k, 2 * k + 2);
        ok = ok && microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, want) == 0;
    }
    CHECK(ok);

    /* setting an input discards the last outputs; reset forgets the inputs */
    CHECK(microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_OK);
    CHECK(microjet_set_int(&run, n, 1) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_ERR_NOT_EVALUATED);
    CHECK(microjet_reset(&run) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_ERR_MISSING_INPUT);
}

/* What microjet_set_inputs_json leaves behind when a value is wrong: the inputs before it stay
 * valid, whatever is set and evaluated next, and the wrong one is not set. */
static void check_failed_inputs(microjet_run* run) {
    static const char* const good = "{\"mode\": \"heat\", \"xs\": [1, 2], \"p\": {\"a\": 1, \"b\": 2}, \"t\": 1}";
    static const char* const bad_int = "{\"mode\": \"cool\", \"xs\": [3, 4], \"p\": {\"a\": 3, \"b\": 4}, \"t\": 1.5}";
    static const char* const bad_list = "{\"mode\": \"dry\", \"xs\": [5, \"six\"], \"t\": 9}";
    static const char* const bad_record = "{\"p\": {\"a\": 5, \"b\": null}}";
    char out[128];

    CHECK(microjet_set_inputs_json(run, good, strlen(good)) == MICROJET_OK && microjet_eval(run) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, "{\"m\":\"heat?\",\"n\":[1,2,3],\"u\":4}") == 0);

    CHECK(microjet_set_inputs_json(run, bad_int, strlen(bad_int)) == MICROJET_ERR_INPUT);
    CHECK(microjet_eval(run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(run), "missing input 't'") == 0);
    CHECK(microjet_set_int(run, 3, 2) == MICROJET_OK && microjet_eval(run) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, "{\"m\":\"cool?\",\"n\":[3,4,7],\"u\":9}") == 0);

    /* half a list or a record is never used, and t, after the bad list, keeps its value */
    CHECK(microjet_set_inputs_json(run, bad_list, strlen(bad_list)) == MICROJET_ERR_INPUT);
    CHECK(microjet_eval(run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(run), "missing input 'xs'") == 0);
    CHECK(microjet_set_inputs_json(run, "{\"xs\": []}", 10) == MICROJET_OK && microjet_eval(run) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(run, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, "{\"m\":\"dry?\",\"n\":[7],\"u\":9}") == 0);
    CHECK(microjet_set_inputs_json(run, bad_record, strlen(bad_record)) == MICROJET_ERR_INPUT);
    CHECK(microjet_eval(run) == MICROJET_ERR_MISSING_INPUT && strcmp(microjet_run_error(run), "missing input 'p'") == 0);

    /* a string set after a failure doesn't land on the ones before it */
    CHECK(microjet_set_inputs_json(run, good, strlen(good)) == MICROJET_OK);
    CHECK(microjet_set_inputs_json(run, bad_int, strlen(bad_int)) == MICROJET_ERR_INPUT);
    CHECK(microjet_set_string(run, 0, "a longer string than before", 27) == MICROJET_OK);
    CHECK(microjet_set_int(run, 3, 1) == MICROJET_OK && microjet_eval(run) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(run, out, sizeof out, NULL) == MICROJET_OK &&
          strcmp(out, "{\"m\":\"a longer string than before?\",\"n\":[3,4,7],\"u\":8}") == 0);
}

static const char* const FAILED_INPUTS_RULE =
    "{\"jet\": \"1\", \"types\": {\"P\": {\"a\": \"int\", \"b\": \"int\"}},"
    " \"inputs\": {\"mode\": \"string\", \"xs\": \"list<int>\", \"p\": \"P\", \"t\": \"int\"},"
    " \"steps\": {\"m\": \"mode + '?'\", \"n\": \"xs + [p.a + p.b]\", \"u\": \"p.a + p.b + t\"},"
    " \"outputs\": [\"m\", \"n\", \"u\"]}";

static void test_failed_inputs(void) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    CHECK(microjet_load_json(&prog, FAILED_INPUTS_RULE, strlen(FAILED_INPUTS_RULE), buf, sizeof buf, &problem) == MICROJET_OK);
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    check_failed_inputs(&run);
}

#if MICROJET_ALLOCATOR
/* An allocator that counts what it lends, and can be told to fail after `budget` blocks. */
typedef struct {
    size_t live, blocks, calls, budget;
} pool_t;
static void* pool_alloc(void* user, size_t size) {
    pool_t* p = (pool_t*)user;
    size_t* b;
    if (p->calls++ >= p->budget) return NULL;
    b = (size_t*)malloc(size + 16);
    if (!b) return NULL;
    b[0] = size;
    p->live += size;
    ++p->blocks;
    return (unsigned char*)b + 16;
}
static void pool_free(void* user, void* ptr) {
    pool_t* p = (pool_t*)user;
    size_t* b = (size_t*)(void*)((unsigned char*)ptr - 16);
    p->live -= b[0];
    --p->blocks;
    free(b);
}

static const char* const LISTS =
    "{\"jet\": \"1\", \"inputs\": {\"name\": \"string\", \"xs\": \"list<int>\", \"n\": \"int = 3\"},"
    " \"steps\": {\"hi\": \"name.upper()\", \"ys\": \"xs.map(x => x * n).filter(y => y > 2)\", \"big\": \"xs.map(x => [x, x + 1, x + 2])\"},"
    " \"outputs\": [\"hi\", \"ys\", \"big\"]}";

static void test_allocator(void) {
    pool_t pool = {0, 0, 0, (size_t)-1};
    microjet_allocator al = {pool_alloc, pool_free, &pool, 0};
    microjet_program prog, prog2;
    microjet_problem problem;
    microjet_run run, run2;
    char out[4096], json[2048];
    size_t n = 0, after_load;
    int k, ok = 1;

    /* the program keeps one block of about its own size; loading gives the rest back */
    CHECK(microjet_load_json_alloc(&prog, LISTS, strlen(LISTS), NULL, 0, &al, &problem) == MICROJET_OK);
    CHECK(pool.blocks == 1 && pool.live == microjet_program_size(&prog) + 8);
    after_load = pool.live;

    /* two runs of one program at once, each in chunks of its own */
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_begin(&run2, &prog) == MICROJET_OK);
    n += (size_t)snprintf(json + n, sizeof json - n, "{\"name\": \"ada\", \"xs\": [");
    for (k = 0; k < 200; ++k) n += (size_t)snprintf(json + n, sizeof json - n, "%s%d", k ? ", " : "", k);
    n += (size_t)snprintf(json + n, sizeof json - n, "]}");
    CHECK(microjet_set_inputs_json(&run, json, n) == MICROJET_OK);
    CHECK(microjet_set_inputs_json(&run2, "{\"name\": \"bo\", \"xs\": [1]}", 25) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK && microjet_eval(&run2) == MICROJET_OK);
    CHECK(microjet_get_outputs_json(&run2, out, sizeof out, NULL) == MICROJET_OK && strcmp(out, "{\"hi\":\"BO\",\"ys\":[3],\"big\":[[1,2,3]]}") == 0);
    CHECK(pool.live > after_load + 200 * 4 * 8);

    /* evaluating again and again, and new inputs after reset, keep memory flat */
    {
        size_t before = pool.live;
        for (k = 0; k < 2000 && ok; ++k) {
            ok = microjet_reset(&run2) == MICROJET_OK && microjet_set_inputs_json(&run2, json, n) == MICROJET_OK && microjet_eval(&run2) == MICROJET_OK;
            ok = ok && microjet_eval(&run2) == MICROJET_OK;
        }
        CHECK(ok);
        CHECK(pool.live <= before + 16384);
        before = pool.live;
        for (k = 0; k < 2000 && ok; ++k) ok = microjet_reset(&run2) == MICROJET_OK && microjet_set_inputs_json(&run2, json, n) == MICROJET_OK && microjet_eval(&run2) == MICROJET_OK;
        CHECK(ok && pool.live == before);
    }
    microjet_end(&run);
    microjet_end(&run2);
    CHECK(pool.live == after_load && pool.blocks == 1);
    CHECK(microjet_eval(&run) == MICROJET_ERR_LOAD); /* an ended run is not usable */
    CHECK(microjet_get_outputs_json(&run, out, sizeof out, NULL) == MICROJET_ERR_LOAD);

    /* max_bytes caps a run (begun with an allocator of its own): past it, setting inputs or
     * evaluating fails cleanly */
    al.max_bytes = 1500;
    CHECK(microjet_begin_alloc(&run, &prog, &al) == MICROJET_OK);
    CHECK(microjet_set_inputs_json(&run, json, n) == MICROJET_ERR_NO_MEMORY);
    CHECK(microjet_set_inputs_json(&run, "{\"name\": \"ada\", \"xs\": [1, 2]}", 29) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    microjet_end(&run);
    CHECK(pool.live == after_load);
    /* ...and a program */
    al.max_bytes = 600;
    CHECK(microjet_load_json_alloc(&prog2, LISTS, strlen(LISTS), NULL, 0, &al, &problem) == MICROJET_ERR_NO_MEMORY);
    CHECK(strcmp(problem.code, "no_memory") == 0 && strcmp(problem.path, "allocator") == 0);
    CHECK(pool.live == after_load);
    al.max_bytes = 0;

    microjet_program_free(&prog);
    CHECK(pool.live == 0 && pool.blocks == 0);

    /* a wrong input gives back only what it took itself */
    CHECK(microjet_load_json_alloc(&prog, FAILED_INPUTS_RULE, strlen(FAILED_INPUTS_RULE), NULL, 0, &al, &problem) == MICROJET_OK);
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    check_failed_inputs(&run);
    microjet_end(&run);
    microjet_program_free(&prog);
    CHECK(pool.live == 0 && pool.blocks == 0);

    /* an allocator that runs dry at any point: every call either works or says NO_MEMORY, and
     * nothing is lost */
    for (pool.budget = 0; pool.budget < 60; ++pool.budget) {
        microjet_status s;
        pool.calls = 0;
        s = microjet_load_json_alloc(&prog, LISTS, strlen(LISTS), NULL, 0, &al, &problem);
        CHECK(s == MICROJET_OK || s == MICROJET_ERR_NO_MEMORY);
        if (s == MICROJET_OK) {
            s = microjet_begin(&run, &prog);
            if (s == MICROJET_OK) s = microjet_set_inputs_json(&run, json, n);
            if (s == MICROJET_OK) s = microjet_eval(&run);
            if (s == MICROJET_OK) s = microjet_get_outputs_json(&run, out, sizeof out, NULL);
            CHECK(s == MICROJET_OK || s == MICROJET_ERR_NO_MEMORY);
            if (pool.budget == 59) CHECK(s == MICROJET_OK); /* enough blocks for everything */
            microjet_end(&run);
            microjet_program_free(&prog);
        }
        CHECK(pool.live == 0 && pool.blocks == 0);
    }
}
#endif

/* Deeply nested rules load and run inside a 32 KB stack (sanitizers aside): nothing in micro-jet recurses. */
static const char* deep_rule(void) {
    static char text[4096];
    size_t n = 0;
    int k;
    n += (size_t)sprintf(text + n, "{\"jet\": \"1\", \"inputs\": {\"x\": \"int\"}, \"steps\": {\"a\": \"");
    for (k = 0; k < 95; ++k) text[n++] = '(';
    n += (size_t)sprintf(text + n, "x + 1");
    for (k = 0; k < 95; ++k) text[n++] = ')';
    for (k = 0; k < 40; ++k) n += (size_t)sprintf(text + n, " + x");
    n += (size_t)sprintf(text + n, "\", \"b\": \"if a > 3 then -(-(-(-a))) else !true ? 1 : 2\"}, \"outputs\": [\"a\", \"b\"]}");
    return text;
}

static void* small_stack(void* arg) {
    static unsigned char big[72 * 1024];
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    int64_t a = 0, b = 0;
    const char* rule = deep_rule();
    (void)arg;
    if (microjet_load_json(&prog, rule, strlen(rule), big, sizeof big, &problem) != MICROJET_OK) {
        char text[256];
        microjet_problem_format(&problem, text, sizeof text);
        printf("FAIL %s:%d: deep rule: %s: %s\n", __FILE__, __LINE__, problem.code, text);
        ++failures;
        return NULL;
    }
    CHECK(microjet_begin(&run, &prog) == MICROJET_OK);
    CHECK(microjet_set_int(&run, microjet_input_index(&prog, "x"), 2) == MICROJET_OK);
    CHECK(microjet_eval(&run) == MICROJET_OK);
    CHECK(microjet_get_int(&run, 0, &a) == MICROJET_OK && a == 83);
    CHECK(microjet_get_int(&run, 1, &b) == MICROJET_OK && b == 83);
    return NULL;
}

static void test_small_stack(void) {
    pthread_t thread;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, MICROJET_TEST_STACK);
    CHECK(pthread_create(&thread, &attr, small_stack, NULL) == 0);
    pthread_join(thread, NULL);
    pthread_attr_destroy(&attr);
}

/* As a callback on a device would: it doesn't check whether the result fits. */
static int measure(void* user, const char* args, size_t args_len, char* result, size_t result_size) {
    (void)user, (void)args, (void)args_len;
    snprintf(result, result_size, "%s", "45.123456789");
    return 0;
}

/* A host function's result that is cut off is never used: 45.12 is a number too. */
static void test_host_result_cut_off(void) {
    static const microjet_function fns[] = {{"measure", "int -> double", measure, NULL}};
    const char* rule = "{\"jet\": \"1\", \"steps\": {\"t\": \"measure(1)\"}, \"outputs\": [\"t\"]}";
    static double space[512];
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    double t = 0;
    size_t size;
    int fits = 0, wrong = 0;
    CHECK(microjet_load_json_with(&prog, rule, strlen(rule), fns, 1, buf, sizeof buf, &problem) == MICROJET_OK);
    for (size = 0; size <= sizeof space; ++size) {
        microjet_status s = microjet_begin_in(&run, &prog, space, size);
        if (s == MICROJET_OK) s = microjet_eval(&run);
        if (s == MICROJET_ERR_NO_MEMORY) continue;
        if (s == MICROJET_OK && microjet_get_double(&run, 0, &t) == MICROJET_OK && t == 45.123456789) ++fits;
        else ++wrong;
    }
    CHECK(fits > 0 && wrong == 0);
}

int main(void) {
    test_typed();
    test_buffers();
    test_problems();
    test_records();
    test_lists();
    test_strings_and_hosts();
    test_host_result_cut_off();
    test_long_lived();
    test_failed_inputs();
#if MICROJET_ALLOCATOR
    test_allocator();
#endif
    test_small_stack();
    printf("c-micro api: %s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
