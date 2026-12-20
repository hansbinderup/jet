// micro-jet on Zephyr: one rule in a fixed buffer, and rules from a k_heap pool.
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/sys_heap.h>

#include <microjet/microjet.hpp>

// Rules arrive as text: over the air, from flash or from a file system. Here they are constants
// (R"jet(...)jet" because the rules contain )").
static const char fan_rule[] = R"jet({
  "jet": "0.1",
  "inputs": { "temp": "double" },
  "steps": {
    "fan": "if temp > 30.0 then 3 else if temp > 25.0 then 2 else if temp > 20.0 then 1 else 0"
  },
  "outputs": ["fan"]
})jet";

static const char shipping_rule[] = R"jet({
  "jet": "0.1",
  "types": { "Order": { "price": "double", "qty": "int" } },
  "inputs": { "orders": "list<Order>", "country": "string", "is_member": "bool = false" },
  "steps": {
    "total": "orders.map(o => o.price * o.qty).sum()",
    "is_domestic": "country in ['DK', 'SE', 'NO']",
    "free_ship": "is_member || total >= 500",
    "fee": "if free_ship then 0 else if is_domestic then 39 else 99"
  },
  "outputs": ["fee", "total"]
})jet";

static const char split_rule[] = R"jet({
  "jet": "0.1",
  "inputs": { "bill": "int", "people": "int" },
  "steps": { "share": "bill / people" },
  "outputs": ["share"]
})jet";

// One rule on a small device: a static buffer holds the program, and runs use the rest.
static unsigned char fan_buf[4096];

static void fixed_buffer() {
    auto fan = microjet::parse(fan_rule, fan_buf);
    if (!fan) {
        printk("fan rule: %s\n", fan.problem().message);
        return;
    }
    microjet::Run run(fan);
    for (double temp : {18.5, 27.0, 31.5}) {
        run.set("temp", temp);
        if (run.eval() != MICROJET_OK) {
            printk("fan: %s\n", run.error());
            return;
        }
        // printk has no %f: print tenths as integers.
        const int tenths = static_cast<int>(temp * 10);
        printk("fan at %d.%d C: %d\n", tenths / 10, tenths % 10, static_cast<int>(run.get_int("fan").value_or(-1)));
    }
}

// Many rules: each holds exactly its own size from a k_heap and gives it back when it goes. Runs
// take chunks from the same heap. The allocator is any type with allocate and deallocate.
K_HEAP_DEFINE(rules_heap, 16384);

struct RulesHeap {
    void* allocate(std::size_t size) { return k_heap_alloc(&rules_heap, size, K_NO_WAIT); }
    void deallocate(void* ptr) { k_heap_free(&rules_heap, ptr); }
};
using Rules = microjet::Program<RulesHeap>;

static void memory_pool() {
    Rules shipping = Rules::parse(shipping_rule);
    Rules split = Rules::parse(split_rule);
    if (!shipping || !split) {
        printk("load: %s\n", microjet_status_name(!shipping ? shipping.status() : split.status()));
        return;
    }

    microjet::Run order(shipping), bill(split);
    char out[64];
    order.set_json(R"({"country": "SE", "orders": [{"price": 120.5, "qty": 2}, {"price": 30, "qty": 1}]})");
    if (order.eval() == MICROJET_OK && order.outputs_json(out) == MICROJET_OK) printk("shipping: %s\n", out);

    bill.set("bill", 100);
    bill.set("people", 4);
    if (bill.eval() == MICROJET_OK && bill.outputs_json(out) == MICROJET_OK) printk("split: %s\n", out);
}  // runs and rules give their memory back here

int main() {
    fixed_buffer();
    memory_pool();

    sys_memory_stats stats;
    sys_heap_runtime_stats_get(&rules_heap.heap, &stats);
    printk("pool: %u bytes in use\n", static_cast<unsigned>(stats.allocated_bytes));
    return 0;
}
