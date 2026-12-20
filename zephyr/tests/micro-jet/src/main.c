/* micro-jet on Zephyr: the C API with Kconfig's features, a fixed buffer and k_heap pools. */
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <zephyr/ztest.h>
#include <microjet/microjet.h>
#include <string.h>

#define EVAL(prog, inputs, out) microjet_evaluate_json(prog, inputs, strlen(inputs), out, sizeof out)

static const char sum_rule[] = "{\"jet\": \"0.1\", \"inputs\": {\"a\": \"int\", \"b\": \"int\"},"
                               " \"steps\": {\"sum\": \"a + b\", \"big\": \"a + b > 10\"}, \"outputs\": [\"sum\", \"big\"]}";
static const char double_rule[] = "{\"jet\": \"0.1\", \"inputs\": {\"temp\": \"double\"},"
                                  " \"steps\": {\"hot\": \"temp * 1.5 > 40.0\"}, \"outputs\": [\"hot\"]}";
static const char string_rule[] = "{\"jet\": \"0.1\", \"inputs\": {\"name\": \"string\"},"
                                  " \"steps\": {\"loud\": \"name.upper()\"}, \"outputs\": [\"loud\"]}";
static const char list_rule[] = "{\"jet\": \"0.1\", \"inputs\": {\"xs\": \"list<int>\"},"
                                " \"steps\": {\"total\": \"xs.map(x => x * 2).sum()\"}, \"outputs\": [\"total\"]}";

static unsigned char buf[4096];

/* Loads `rule`: MICROJET_OK if the build has `feature`, else a load error with code "unsupported". */
static void expect_load(const char* rule, int feature, microjet_program* prog, microjet_problem* problem) {
    microjet_status s = microjet_load_json(prog, rule, strlen(rule), buf, sizeof buf, problem);
    if (feature) {
        zassert_equal(s, MICROJET_OK, "load: %s %s", problem->path, problem->message);
    } else {
        zassert_equal(s, MICROJET_ERR_LOAD);
        zassert_str_equal(problem->code, "unsupported");
    }
}

ZTEST(jet_micro, test_fixed_buffer) {
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;
    int64_t sum = 0;
    int big = 0;
    char out[64];

    expect_load(sum_rule, 1, &prog, &problem);
    zassert_equal(microjet_begin(&run, &prog), MICROJET_OK);
    for (int i = 0; i < 100; ++i) {   /* a long-lived run: memory stays flat */
        zassert_ok(microjet_set_int(&run, microjet_input_index(&prog, "a"), i));
        zassert_ok(microjet_set_int(&run, microjet_input_index(&prog, "b"), 7));
        zassert_ok(microjet_eval(&run));
        zassert_ok(microjet_get_int(&run, microjet_output_index(&prog, "sum"), &sum));
        zassert_ok(microjet_get_bool(&run, microjet_output_index(&prog, "big"), &big));
        zassert_equal(sum, i + 7);
        zassert_equal(big, i + 7 > 10);
    }
    zassert_ok(EVAL(&prog, "{\"a\": 2, \"b\": 3}", out));
    zassert_str_equal(out, "{\"sum\":5,\"big\":false}");
}

ZTEST(jet_micro, test_features) {
    microjet_program prog;
    microjet_problem problem;
    char out[64];

    expect_load(double_rule, MICROJET_DOUBLES, &prog, &problem);
    if (MICROJET_DOUBLES) {
        zassert_ok(EVAL(&prog, "{\"temp\": 30.5}", out));
        zassert_str_equal(out, "{\"hot\":true}");
    }
    expect_load(string_rule, MICROJET_STRINGS, &prog, &problem);
    if (MICROJET_STRINGS) {
        zassert_ok(EVAL(&prog, "{\"name\": \"ada\"}", out));
        zassert_str_equal(out, "{\"loud\":\"ADA\"}");
    }
    expect_load(list_rule, MICROJET_LISTS, &prog, &problem);
    if (MICROJET_LISTS) {
        zassert_ok(EVAL(&prog, "{\"xs\": [1, 2, 3]}", out));
        zassert_str_equal(out, "{\"total\":12}");
    }
}

ZTEST(jet_micro, test_problems) {
    static const char typo[] = "{\"jet\": \"0.1\", \"inputs\": {\"a\": \"int\"}, \"steps\": {\"b\": \"a + c\"}, \"outputs\": [\"b\"]}";
    microjet_program prog;
    microjet_problem problem;
    microjet_run run;

    zassert_equal(microjet_load_json(&prog, typo, strlen(typo), buf, sizeof buf, &problem), MICROJET_ERR_LOAD);
    zassert_str_equal(problem.path, "steps.b");
    if (MICROJET_ERROR_STRINGS) zassert_not_null(strstr(problem.message, "'c'"), "%s", problem.message);

    /* a runtime error leaves the program fine for the next call */
    expect_load(sum_rule, 1, &prog, &problem);
    zassert_ok(microjet_begin(&run, &prog));
    zassert_ok(microjet_set_int(&run, microjet_input_index(&prog, "a"), INT64_MAX));
    zassert_ok(microjet_set_int(&run, microjet_input_index(&prog, "b"), 1));
    zassert_not_equal(microjet_eval(&run), MICROJET_OK);
    zassert_ok(microjet_set_int(&run, microjet_input_index(&prog, "a"), 1));
    zassert_ok(microjet_eval(&run));

    /* too small a buffer is an error, never a crash */
    zassert_equal(microjet_load_json(&prog, sum_rule, strlen(sum_rule), buf, 64, &problem), MICROJET_ERR_NO_MEMORY);
}

#if MICROJET_ALLOCATOR
K_HEAP_DEFINE(test_heap, 8192);

/* An allocator over a k_heap, as the guide writes it. */
static void* heap_alloc(void* heap, size_t size) { return k_heap_alloc(heap, size, K_NO_WAIT); }
static void heap_free(void* heap, void* ptr) { k_heap_free(heap, ptr); }

static microjet_allocator k_heap_pool(struct k_heap* heap, size_t max_bytes) {
    microjet_allocator a = {heap_alloc, heap_free, heap, max_bytes};
    return a;
}

static size_t in_use(struct k_heap* heap) {
    struct sys_memory_stats stats;
    sys_heap_runtime_stats_get(&heap->heap, &stats);
    return stats.allocated_bytes;
}

ZTEST(jet_micro, test_k_heap) {
    const microjet_allocator pool = k_heap_pool(&test_heap, 0);
    microjet_program a, b;
    microjet_problem problem;
    microjet_run ra, rb;
    int64_t sum = 0;

    zassert_ok(microjet_load_json_alloc(&a, sum_rule, strlen(sum_rule), NULL, 0, &pool, &problem));
    zassert_ok(microjet_load_json_alloc(&b, sum_rule, strlen(sum_rule), NULL, 0, &pool, &problem));
    zassert_equal(in_use(&test_heap) >= 2 * microjet_program_size(&a), true);
    zassert_ok(microjet_begin(&ra, &a));
    zassert_ok(microjet_begin(&rb, &b));
    for (int i = 0; i < 50; ++i) {
        zassert_ok(microjet_set_int(&ra, microjet_input_index(&a, "a"), i));
        zassert_ok(microjet_set_int(&ra, microjet_input_index(&a, "b"), 1));
        zassert_ok(microjet_set_int(&rb, microjet_input_index(&b, "a"), i));
        zassert_ok(microjet_set_int(&rb, microjet_input_index(&b, "b"), 2));
        zassert_ok(microjet_eval(&ra));
        zassert_ok(microjet_eval(&rb));
        zassert_ok(microjet_get_int(&rb, microjet_output_index(&b, "sum"), &sum));
        zassert_equal(sum, i + 2);
    }
    microjet_end(&ra);
    microjet_end(&rb);
    microjet_program_free(&a);
    microjet_program_free(&b);
    zassert_equal(in_use(&test_heap), 0, "%u bytes still in use", (unsigned)in_use(&test_heap));

    /* a cap, or a heap that runs dry, is MICROJET_ERR_NO_MEMORY */
    const microjet_allocator capped = k_heap_pool(&test_heap, 64);
    zassert_equal(microjet_load_json_alloc(&a, sum_rule, strlen(sum_rule), NULL, 0, &capped, &problem), MICROJET_ERR_NO_MEMORY);
    zassert_equal(in_use(&test_heap), 0);
}
#endif

ZTEST_SUITE(jet_micro, NULL, NULL, NULL, NULL, NULL);
