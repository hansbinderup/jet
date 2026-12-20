// micro-jet on Zephyr from C++: Program<> in a buffer, and Program<Alloc> over k_heaps.
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <zephyr/ztest.h>

#include <microjet/microjet.hpp>

static const char sum_rule[] = R"({"jet": "0.1", "inputs": {"a": "int", "b": "int"},
  "steps": {"sum": "a + b", "big": "a + b > 10"}, "outputs": ["sum", "big"]})";

static unsigned char buf[4096];

ZTEST(jet_micro_cpp, test_fixed) {
    auto rules = microjet::parse(sum_rule, buf);
    zassert_true(rules.ok(), "%s", rules.problem().message);
    microjet::Run run(rules);
    zassert_ok(run.set("a", 4));
    zassert_ok(run.set("b", 9));
    zassert_ok(run.eval());
    zassert_equal(run.get_int("sum").value_or(-1), 13);
    zassert_true(run.get_bool("big").value_or(false));
}

#if MICROJET_ALLOCATOR
K_HEAP_DEFINE(cpp_heap, 8192);

// Allocators over a k_heap, as the guide writes them: one with no state, one passed by reference.
struct CppHeap {
    void* allocate(std::size_t size) { return k_heap_alloc(&cpp_heap, size, K_NO_WAIT); }
    void deallocate(void* ptr) { k_heap_free(&cpp_heap, ptr); }
};

struct KHeap {
    k_heap* heap;
    void* allocate(std::size_t size) { return k_heap_alloc(heap, size, K_NO_WAIT); }
    void deallocate(void* ptr) { k_heap_free(heap, ptr); }
};

static size_t in_use(k_heap* heap) {
    sys_memory_stats stats;
    sys_heap_runtime_stats_get(&heap->heap, &stats);
    return stats.allocated_bytes;
}

ZTEST(jet_micro_cpp, test_stateless_heap) {
    using Rules = microjet::Program<CppHeap>;
    {
        Rules a = Rules::parse(sum_rule);
        Rules b = Rules::parse(sum_rule);
        zassert_true(a.ok() && b.ok());
        microjet::Run ra(a), rb(b);
        zassert_ok(ra.set("a", 1));
        zassert_ok(ra.set("b", 2));
        zassert_ok(ra.eval());
        zassert_equal(ra.get_int("sum").value_or(-1), 3);
    }
    zassert_equal(in_use(&cpp_heap), 0, "%u bytes still in use", static_cast<unsigned>(in_use(&cpp_heap)));
}

ZTEST(jet_micro_cpp, test_k_heap) {
    KHeap pool{&cpp_heap};
    {
        auto rules = microjet::Program<KHeap>::parse(sum_rule, pool);
        zassert_true(rules.ok());
        char out[64];
        zassert_ok(microjet::evaluate(rules, R"({"a": 5, "b": 6})", out));
        zassert_str_equal(out, R"({"sum":11,"big":true})");
    }
    zassert_equal(in_use(&cpp_heap), 0);
}
#endif

ZTEST_SUITE(jet_micro_cpp, NULL, NULL, NULL, NULL, NULL);
