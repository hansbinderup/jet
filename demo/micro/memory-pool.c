#define MICROJET_IMPLEMENTATION   /* in exactly one .c file */
#include "microjet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t read_file(const char* path, char* text, size_t size) {   /* on a device, rules arrive over the air */
    FILE* f = fopen(path, "rb");
    size_t n = f ? fread(text, 1, size - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    return n;
}

/* The pool: on a device a k_heap, a FreeRTOS heap or TLSF; here, malloc with a byte count. */
static size_t in_use = 0;
static void* pool_alloc(void* user, size_t size) {
    size_t* block = (size_t*)malloc(size + 16);
    (void)user;
    if (!block) return NULL;   /* micro-jet reports MICROJET_ERR_NO_MEMORY */
    *block = size;
    in_use += size;
    return (unsigned char*)block + 16;
}
static void pool_free(void* user, void* ptr) {
    size_t* block = (size_t*)(void*)((unsigned char*)ptr - 16);
    (void)user;
    in_use -= *block;
    free(block);
}
static const microjet_allocator pool = {pool_alloc, pool_free, NULL, 0};   /* 0: no cap */

static char text[2048];

int main(void) {
    microjet_program shipping, split;
    microjet_problem problem;
    microjet_run order, bill;
    char out[128];
    const char* basket = "{\"country\": \"SE\", \"orders\": [{\"price\": 120.5, \"qty\": 2}, {\"price\": 30, \"qty\": 1}]}";
    size_t len;

    /* Each rule holds exactly its own size from the pool. */
    len = read_file("shipping.jet.json", text, sizeof text);
    if (microjet_load_json_alloc(&shipping, text, len, NULL, 0, &pool, &problem) != MICROJET_OK) return 1;
    len = read_file("split.jet.json", text, sizeof text);
    if (microjet_load_json_alloc(&split, text, len, NULL, 0, &pool, &problem) != MICROJET_OK) return 1;

    /* Runs take chunks from the same pool, and any number can exist at once. */
    microjet_begin(&order, &shipping);
    microjet_begin(&bill, &split);
    microjet_set_inputs_json(&order, basket, strlen(basket));
    microjet_eval(&order);
    microjet_get_outputs_json(&order, out, sizeof out, NULL);
    puts(out); /* {"fee":39,"total":271} */

    microjet_set_int(&bill, microjet_input_index(&split, "bill"), 100);
    microjet_set_int(&bill, microjet_input_index(&split, "people"), 4);
    microjet_eval(&bill);
    microjet_get_outputs_json(&bill, out, sizeof out, NULL);
    puts(out); /* {"share":25} */

    /* Give everything back. */
    microjet_end(&order);
    microjet_end(&bill);
    microjet_program_free(&shipping);
    microjet_program_free(&split);
    printf("pool: %lu bytes in use\n", (unsigned long)in_use); /* pool: 0 bytes in use */
    return 0;
}
