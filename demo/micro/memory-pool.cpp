#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <microjet/microjet.hpp>

static const char shipping_rule[] = {
#include "rules/shipping.jet.json.inc"
};
static const char split_rule[] = {
#include "rules/split.jet.json.inc"
};

// The pool for every rule on the device.
K_HEAP_DEFINE(rules_heap, 16384);

// The allocator: any type with allocate and deallocate. No base class, no virtual functions.
// Don't wait: when the heap is full, micro-jet reports MICROJET_ERR_NO_MEMORY.
struct RulesHeap {
    void* allocate(std::size_t size) { return k_heap_alloc(&rules_heap, size, K_NO_WAIT); }
    void deallocate(void* ptr) { k_heap_free(&rules_heap, ptr); }
};
using Rules = microjet::Program<RulesHeap>;

int main() {
    {
        // Each rule holds exactly its own size from the pool.
        const Rules shipping = Rules::parse({shipping_rule, sizeof shipping_rule});
        const Rules split = Rules::parse({split_rule, sizeof split_rule});
        if (!shipping || !split) return -1;

        // Runs take chunks from the same pool, and any number can exist at once.
        microjet::Run order(shipping), bill(split);
        char out[64];
        order.set_json(R"({"country": "SE", "orders": [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]})");
        if (order.eval() == MICROJET_OK && order.outputs_json(out) == MICROJET_OK) printk("%s\n", out);
        // {"fee":39,"total":271}

        bill.set("bill", 100);
        bill.set("people", 4);
        if (bill.eval() == MICROJET_OK && bill.outputs_json(out) == MICROJET_OK) printk("%s\n", out);
        // {"share":25}
    }   // runs and rules give their memory back here: a rule replaced over the air goes the same way

    sys_memory_stats stats;
    sys_heap_runtime_stats_get(&rules_heap.heap, &stats);
    printk("pool: %u bytes in use\n", static_cast<unsigned>(stats.allocated_bytes));   // pool: 0 bytes in use
    return 0;
}
