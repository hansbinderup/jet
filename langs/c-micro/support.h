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
#define MICROJET_ALLOCATOR 1
#define MICROJET_CHUNK_SIZE 1024
typedef struct microjet_allocator {
    void* (*alloc)(void* user, size_t size);
    void (*free)(void* user, void* ptr);
    void* user;
    size_t max_bytes;
} microjet_allocator;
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

#if MICROJET_ALLOCATOR
/* A block taken from the app's allocator; an arena's chunks are a list, newest first. */
typedef struct microjet__chunk {
    struct microjet__chunk* prev;
    size_t size; /* bytes taken from the allocator, this header included */
} microjet__chunk;
#define MICROJET__CHUNK_HEAD ((sizeof(microjet__chunk) + 7u) & ~(size_t)7u)
#endif

/* A bump allocator over a buffer the app owns, or, with an allocator, over chunks it takes from
 * the allocator as it needs them. */
typedef struct microjet__arena {
    unsigned char* base;
    size_t size;
    size_t used;
#if MICROJET_ALLOCATOR
    const microjet_allocator* al; /* NULL: a fixed buffer */
    microjet__chunk* chunk;       /* the chunk base points into */
    size_t* taken;                /* bytes taken from al so far, for its max_bytes */
#endif
} microjet__arena;

#if MICROJET_ALLOCATOR
static void microjet__enter(microjet__arena* a, microjet__chunk* c) {
    a->chunk = c;
    a->base = c ? (unsigned char*)c + MICROJET__CHUNK_HEAD : NULL;
    a->size = c ? c->size - MICROJET__CHUNK_HEAD : 0;
}

/* Takes a new chunk with room for n bytes, or returns 0. */
static int microjet__new_chunk(microjet__arena* a, size_t n) {
    const microjet_allocator* al = a->al;
    microjet__chunk* c;
    size_t size, need;
    if (!al || n > (SIZE_MAX >> 1)) return 0;
    need = MICROJET__CHUNK_HEAD + n + 8;
    size = need < MICROJET_CHUNK_SIZE ? MICROJET_CHUNK_SIZE : need;
    if (al->max_bytes) {
        size_t left = *a->taken < al->max_bytes ? al->max_bytes - *a->taken : 0;
        if (size > left) size = need; /* a smaller chunk may still fit */
        if (size > left) return 0;
    }
    c = (microjet__chunk*)al->alloc(al->user, size);
    if (!c) return 0;
    *a->taken += size;
    c->prev = a->chunk;
    c->size = size;
    microjet__enter(a, c);
    a->used = 0;
    return 1;
}

/* Gives back the chunks taken after `keep` (NULL: all of them). a->used is the caller's to set. */
static void microjet__drop(microjet__arena* a, void* keep) {
    if (a->chunk == (microjet__chunk*)keep) return;
    while (a->chunk && a->chunk != (microjet__chunk*)keep) {
        microjet__chunk* c = a->chunk;
        a->chunk = c->prev;
        *a->taken -= c->size;
        a->al->free(a->al->user, c);
    }
    microjet__enter(a, a->chunk);
}
#define MICROJET__CHUNK(a) ((void*)(a).chunk)
#else
#define microjet__drop(a, keep) ((void)(a), (void)(keep))
#define MICROJET__CHUNK(a) ((void*)0)
#endif

static void* microjet__alloc(microjet__arena* a, size_t n) {
    size_t pad = a->base ? (size_t)(-(intptr_t)(a->base + a->used)) & 7u : 0;
    if (!a->base || a->used + pad > a->size || n > a->size - a->used - pad) {
#if MICROJET_ALLOCATOR
        if (!microjet__new_chunk(a, n)) return NULL;
        pad = (size_t)(-(intptr_t)a->base) & 7u;
#else
        return NULL;
#endif
    }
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

/* v as decimal text in buf (room for 21 bytes), without the C library's %lld: embedded printf
 * often leaves long long out. Returns the length. */
#if defined(__GNUC__)
__attribute__((unused))
#endif
static size_t microjet__i64(int64_t v, char* buf) {
    char rev[20];
    size_t n = 0, k = 0;
    uint64_t u = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    do {
        rev[n++] = (char)('0' + (int)(u % 10));
        u /= 10;
    } while (u);
    if (v < 0) buf[k++] = '-';
    while (n) buf[k++] = rev[--n];
    buf[k] = '\0';
    return k;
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
