// Values and failure reporting for micro-jet's ops. Spliced into microjet.h by
// the generator; it is also a normal header so ops.c can be edited with IDE help.
// jet:ide-only:begin
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define MICROJET_ERROR_STRINGS 1
// jet:ide-only:end

/* One value on the evaluator's stack or in a slot. Types are known when the rule loads, so
 * values carry no tag: the loader only ever reads a value as the type it put there. */
typedef union microjet__val {
    int64_t i;
    double d;
    int b;
    const union microjet__val* p; /* a record: its fields, flattened (nested records inline);
                                     a list: its length in p[0].i, then its items */
} microjet__val;

/* A bump allocator over a buffer the app owns. */
typedef struct microjet__arena {
    unsigned char* base;
    size_t size;
    size_t used;
} microjet__arena;

static void* microjet__alloc(microjet__arena* a, size_t n) {
    size_t pad = (size_t)(-(intptr_t)(a->base + a->used)) & 7u;
    if (a->used + pad > a->size || n > a->size - a->used - pad) return NULL;
    a->used += pad;
    {
        void* p = a->base + a->used;
        a->used += n;
        return p;
    }
}

/* What an op can see of the evaluator: where to report a failure, and the arena that new
 * lists come from. */
typedef struct microjet__vm {
    int failed; /* 1: a runtime error, 2: the arena ran out */
    char* error;
    size_t error_size;
    microjet__arena heap;
} microjet__vm;

static microjet__val MICROJET__B(int b) {
    microjet__val v;
    v.i = 0;
    v.b = b ? 1 : 0;
    return v;
}
static microjet__val MICROJET__I(int64_t i) {
    microjet__val v;
    v.i = i;
    return v;
}
static microjet__val MICROJET__D(double d) {
    microjet__val v;
    v.d = d;
    return v;
}

/* Stop the evaluation with a runtime error. Returns a dummy value for the op to return. */
static microjet__val microjet__fail(microjet__vm* vm, const char* message) {
    vm->failed = 1;
#if MICROJET_ERROR_STRINGS
    if (vm->error && vm->error_size) {
        strncpy(vm->error, message, vm->error_size - 1);
        vm->error[vm->error_size - 1] = '\0';
    }
#else
    (void)message;
#endif
    return MICROJET__I(0);
}

#if MICROJET_DOUBLES || MICROJET_STRINGS || MICROJET_LISTS || MICROJET_DATES
static microjet__val microjet__failf(microjet__vm* vm, const char* format, ...) {
    vm->failed = 1;
#if MICROJET_ERROR_STRINGS
    if (vm->error && vm->error_size) {
        va_list args;
        va_start(args, format);
        vsnprintf(vm->error, vm->error_size, format, args);
        va_end(args);
    }
#else
    (void)format;
#endif
    return MICROJET__I(0);
}
#endif

/* A new list of n items (uninitialised) from the arena, or NULL with vm->failed set. */
static microjet__val* microjet__list_new(microjet__vm* vm, int64_t n) {
    microjet__val* l = NULL;
    if (n >= 0 && (uint64_t)n < (uint64_t)(SIZE_MAX / sizeof(microjet__val)) - 1)
        l = (microjet__val*)microjet__alloc(&vm->heap, (size_t)(n + 1) * sizeof(microjet__val));
    if (!l) {
        microjet__fail(vm, "the arena is too small for this evaluation");
        vm->failed = 2;
        return NULL;
    }
    l[0].i = n;
    return l;
}

static microjet__val MICROJET__L(const microjet__val* l) {
    microjet__val v;
    v.p = l;
    return v;
}

#define MICROJET__LEN(l) ((l)[0].i)

/* A string is a pointer to its length in bytes (p[0].i), followed by its UTF-8 bytes and a NUL. */
#define MICROJET__SDATA(p) ((const char*)((p) + 1))

/* A new string of n bytes (uninitialised, NUL-terminated) from the arena, or NULL with
 * vm->failed set. Write its bytes through the returned pointer's data. */
#if MICROJET_STRINGS
static microjet__val* microjet__str_new(microjet__vm* vm, size_t n) {
    microjet__val* s = NULL;
    if (n < SIZE_MAX - sizeof(microjet__val) - 1) s = (microjet__val*)microjet__alloc(&vm->heap, sizeof(microjet__val) + n + 1);
    if (!s) {
        microjet__fail(vm, "the arena is too small for this evaluation");
        vm->failed = 2;
        return NULL;
    }
    s[0].i = (int64_t)n;
    ((char*)(s + 1))[n] = '\0';
    return s;
}

/* A new string holding a copy of `data`, as a value; a dummy value when the arena is full. */
static microjet__val microjet__str(microjet__vm* vm, const char* data, size_t n) {
    microjet__val* s = microjet__str_new(vm, n);
    if (!s) return MICROJET__I(0);
    if (n) memcpy(s + 1, data, n);
    return MICROJET__L(s);
}
#endif
