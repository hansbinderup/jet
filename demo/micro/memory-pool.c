#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <microjet/microjet.h>
#include <string.h>

static const char shipping_rule[] = {
#include "rules/shipping.jet.json.inc"
};
static const char split_rule[] = {
#include "rules/split.jet.json.inc"
};

/* The pool for every rule on the device. */
K_HEAP_DEFINE(rules_heap, 16384);

/* The allocator: two functions over the heap. Don't wait: when the heap is full, micro-jet
 * reports MICROJET_ERR_NO_MEMORY. */
static void* heap_alloc(void* heap, size_t size) { return k_heap_alloc(heap, size, K_NO_WAIT); }
static void heap_free(void* heap, void* ptr) { k_heap_free(heap, ptr); }
static const microjet_allocator pool = {heap_alloc, heap_free, &rules_heap, 0};   /* 0: no cap */

static microjet_program shipping, split;
static microjet_run order, bill;

int main(void) {
    const char* basket = "{\"country\": \"SE\", \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}";
    microjet_problem problem;
    struct sys_memory_stats stats;
    char out[64];

    /* Each rule holds exactly its own size from the pool. */
    if (microjet_load_json_alloc(&shipping, shipping_rule, sizeof shipping_rule, NULL, 0, &pool, &problem) != MICROJET_OK ||
        microjet_load_json_alloc(&split, split_rule, sizeof split_rule, NULL, 0, &pool, &problem) != MICROJET_OK) {
        return -1;
    }

    /* Runs take chunks from the same pool, and any number can exist at once. */
    microjet_begin(&order, &shipping);
    microjet_begin(&bill, &split);
    microjet_set_inputs_json(&order, basket, strlen(basket));
    if (microjet_eval(&order) == MICROJET_OK && microjet_get_outputs_json(&order, out, sizeof out, NULL) == MICROJET_OK) {
        printk("%s\n", out);   /* {"fee":39,"total":271} */
    }

    microjet_set_int(&bill, microjet_input_index(&split, "bill"), 100);
    microjet_set_int(&bill, microjet_input_index(&split, "people"), 4);
    if (microjet_eval(&bill) == MICROJET_OK && microjet_get_outputs_json(&bill, out, sizeof out, NULL) == MICROJET_OK) {
        printk("%s\n", out);   /* {"share":25} */
    }

    /* Give everything back: a rule replaced over the air goes the same way. */
    microjet_end(&order);
    microjet_end(&bill);
    microjet_program_free(&shipping);
    microjet_program_free(&split);
    sys_heap_runtime_stats_get(&rules_heap.heap, &stats);
    printk("pool: %u bytes in use\n", (unsigned)stats.allocated_bytes);   /* pool: 0 bytes in use */
    return 0;
}
