// micro-jet for C++: a thin C++17 layer over microjet.h. No exceptions, no RTTI, no virtual
// functions, and no heap unless you give it one; errors come back as statuses.
//
// One rule in a fixed buffer:
//
//   static unsigned char buf[8192];
//   auto rules = microjet::parse(text, buf);
//   if (!rules) printf("%s\n", rules.problem().message);
//
//   microjet::Run run(rules);
//   run.set("temp", 21.5);
//   if (run.eval() == MICROJET_OK) fan = run.get_int("fan").value_or(0);
//
// Many rules from a pool: any type with allocate(size) and deallocate(ptr) is an allocator.
//
//   struct Heap {
//       void* allocate(std::size_t n) { return k_heap_alloc(&rules_heap, n, K_NO_WAIT); }
//       void deallocate(void* p) { k_heap_free(&rules_heap, p); }
//   };
//   using Rules = microjet::Program<Heap>;
//   Rules rules = Rules::parse(text);   // gives its memory back when it goes
//   microjet::Run run(rules);           // so does the run, which takes chunks from the same pool
//
// Include microjet.h with MICROJET_IMPLEMENTATION defined in one .c or .cpp file of the app (the
// CMake package's microjet::microjet library does that for you).
//
// Jet, https://github.com/hansbinderup/jet. Copyright (c) 2026 Hans Binderup. SPDX-License-Identifier: MIT
#ifndef MICROJET_HPP
#define MICROJET_HPP

#include "microjet.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

/* microjet::Pmr, an allocator over a std::pmr::memory_resource, where the standard library has one. */
#ifndef MICROJET_PMR
#if defined(__has_include)
#if __has_include(<memory_resource>) && MICROJET_ALLOCATOR
#define MICROJET_PMR 1
#endif
#endif
#endif
#ifndef MICROJET_PMR
#define MICROJET_PMR 0
#endif
#if MICROJET_PMR
#include <memory_resource>
#endif

namespace microjet {

using Status = microjet_status;
using Type = microjet_type;
using Problem = microjet_problem;
using Function = microjet_function;

/** A value, or the status that explains why there is none. */
template <class T>
class Result {
public:
    Result(T value) : value_(value), status_(MICROJET_OK) {}
    Result(Status status) : value_(), status_(status) {}

    bool ok() const { return status_ == MICROJET_OK; }
    explicit operator bool() const { return ok(); }
    Status status() const { return status_; }
    /** The value; T() when there is none. */
    const T& value() const { return value_; }
    const T& operator*() const { return value_; }
    T value_or(T fallback) const { return ok() ? value_ : fallback; }

private:
    T value_;
    Status status_;
};

/** The allocator of a program that lives in a buffer the app passes: Program<> is Program<Fixed>. */
struct Fixed {};

namespace detail {

#if MICROJET_ALLOCATOR
template <class A>
inline constexpr bool stateless = std::is_empty_v<A> && std::is_default_constructible_v<A>;

/* The C allocator for A: functions that call A's allocate and deallocate, on `user` (an A the app
 * keeps), or on a fresh A when A has no state. */
template <class A>
struct Thunks {
    static void* alloc(void* user, std::size_t size) {
        if constexpr (stateless<A>) {
            (void)user;
            return A{}.allocate(size);
        } else {
            return static_cast<A*>(user)->allocate(size);
        }
    }
    static void free(void* user, void* ptr) {
        if constexpr (stateless<A>) {
            (void)user;
            A{}.deallocate(ptr);
        } else {
            static_cast<A*>(user)->deallocate(ptr);
        }
    }
    static microjet_allocator make(A* a, std::size_t max_bytes) { return microjet_allocator{alloc, free, a, max_bytes}; }
};
#endif

}  // namespace detail

/**
 * A loaded, checked rule. Load once, evaluate many times.
 *
 * Program<> (Program<Fixed>) lives at the start of a buffer the app passes; see microjet::parse.
 * Program<Alloc> takes exactly its own size from an allocator, gives it back when it is destroyed,
 * and is move-only. Alloc is any type with `void* allocate(std::size_t)` and `void deallocate(void*)`:
 * one with no state is made as needed (Program<Alloc>::parse(text)); one with state is passed by
 * reference and must outlive the program and its runs (Program<Alloc>::parse(text, pool)).
 * A program must stay where it is while runs of it exist.
 */
template <class Alloc = Fixed>
class Program {
public:
    static constexpr bool fixed = std::is_same_v<Alloc, Fixed>;

    Program() = default;
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
    Program(Program&& other) noexcept { take(other); }
    Program& operator=(Program&& other) noexcept {
        if (this != &other) {
            microjet_program_free(&program_);
            take(other);
        }
        return *this;
    }
    ~Program() { microjet_program_free(&program_); }

#if MICROJET_LOAD_JSON
    /**
     * Load rule text into `buf`, which must outlive the program: the program stays at its start,
     * and runs use the rest. `functions` (host functions, see microjet.h) must outlive the
     * program too.
     */
    template <class A = Alloc, std::enable_if_t<std::is_same_v<A, Fixed>, int> = 0>
    static Program parse(std::string_view text, void* buf, std::size_t size, const Function* functions = nullptr, int n_functions = 0) {
        Program p;
        p.status_ = microjet_load_json_with(&p.program_, text.data(), text.size(), functions, n_functions, buf, size, &p.problem_);
        return p;
    }
    template <std::size_t N, class A = Alloc, std::enable_if_t<std::is_same_v<A, Fixed>, int> = 0>
    static Program parse(std::string_view text, unsigned char (&buf)[N], const Function* functions = nullptr, int n_functions = 0) {
        return parse(text, buf, N, functions, n_functions);
    }

#if MICROJET_ALLOCATOR
    /** Load rule text with memory from an allocator that has no state. `max_bytes` (0: no limit)
     * caps the program, and each run of it. */
    template <class A = Alloc, std::enable_if_t<!std::is_same_v<A, Fixed> && detail::stateless<A>, int> = 0>
    static Program parse(std::string_view text, const Function* functions = nullptr, int n_functions = 0, std::size_t max_bytes = 0) {
        return load(text, nullptr, functions, n_functions, max_bytes);
    }
    /** Load rule text with memory from `pool`, which must outlive the program and its runs. */
    template <class A = Alloc, std::enable_if_t<!std::is_same_v<A, Fixed>, int> = 0>
    static Program parse(std::string_view text, A& pool, const Function* functions = nullptr, int n_functions = 0, std::size_t max_bytes = 0) {
        return load(text, &pool, functions, n_functions, max_bytes);
    }
#endif
#endif

#if MICROJET_BYTECODE
    /** Load bytecode from microjet::compile into `buf`, which must outlive the program, as must
     * `functions` (the host functions the rule calls). The bytecode is only read during the call. */
    template <class A = Alloc, std::enable_if_t<std::is_same_v<A, Fixed>, int> = 0>
    static Program from_bytecode(const void* bytecode, std::size_t len, void* buf, std::size_t size, const Function* functions = nullptr,
                                 int n_functions = 0) {
        Program p;
        p.status_ = microjet_load_bytecode_with(&p.program_, bytecode, len, functions, n_functions, buf, size, &p.problem_);
        return p;
    }
    template <std::size_t N, class A = Alloc, std::enable_if_t<std::is_same_v<A, Fixed>, int> = 0>
    static Program from_bytecode(const void* bytecode, std::size_t len, unsigned char (&buf)[N], const Function* functions = nullptr,
                                 int n_functions = 0) {
        return from_bytecode(bytecode, len, buf, N, functions, n_functions);
    }

    /** Load a rule given as bytecode or as JSON text, whichever `data` is (microjet_load_any). */
    template <class A = Alloc, std::enable_if_t<std::is_same_v<A, Fixed>, int> = 0>
    static Program load_any(const void* data, std::size_t len, void* buf, std::size_t size, const Function* functions = nullptr,
                            int n_functions = 0) {
        Program p;
        p.status_ = microjet_load_any(&p.program_, data, len, functions, n_functions, buf, size, &p.problem_);
        return p;
    }
#endif

    bool ok() const { return status_ == MICROJET_OK; }
    explicit operator bool() const { return ok(); }
    /** MICROJET_ERR_LOAD (see problem()) or MICROJET_ERR_NO_MEMORY (the buffer, or the allocator, has too little) if it didn't load. */
    Status status() const { return status_; }
    /** Why the rule didn't load: code, path, line, column, message, hint. */
    const Problem& problem() const { return problem_; }
    /** problem() as one line: "steps.total, column 12: unknown name 'qty'". */
    std::size_t describe(char* buf, std::size_t size) const { return microjet_problem_format(&problem_, buf, size); }

    /** Bytes the program keeps, and the least arena a run needs before any lists or strings. */
    std::size_t size() const { return microjet_program_size(&program_); }
    std::size_t run_size() const { return microjet_run_size(&program_); }

    /** How much work one evaluation may do before it fails: MICROJET_MAX_WORK unless you set another. */
    std::uint32_t max_work() const { return program_.max_work; }
    void set_max_work(std::uint32_t limit) { program_.max_work = limit; }

    int input_count() const { return microjet_input_count(&program_); }
    int output_count() const { return microjet_output_count(&program_); }
    /** An input's or output's index, or -1. */
    int input(std::string_view name) const { return find(&program_, name, microjet_input_count, microjet_input_name); }
    int output(std::string_view name) const { return find(&program_, name, microjet_output_count, microjet_output_name); }
    const char* input_name(int i) const { return microjet_input_name(&program_, i); }
    const char* output_name(int i) const { return microjet_output_name(&program_, i); }
    Type input_type(int i) const { return microjet_input_type(&program_, i); }
    Type output_type(int i) const { return microjet_output_type(&program_, i); }

    /** The C program, for the C API. */
    const microjet_program* c() const { return &program_; }

    static int find(const microjet_program* p, std::string_view name, int (*count)(const microjet_program*),
                    const char* (*name_of)(const microjet_program*, int)) {
        for (int i = 0; i < count(p); ++i)
            if (name == name_of(p, i)) return i;
        return -1;
    }

private:
#if MICROJET_ALLOCATOR && MICROJET_LOAD_JSON
    static Program load(std::string_view text, Alloc* pool, const Function* functions, int n_functions, std::size_t max_bytes) {
        Program p;
        const microjet_allocator allocator = detail::Thunks<Alloc>::make(pool, max_bytes);
        p.status_ = microjet_load_json_alloc(&p.program_, text.data(), text.size(), functions, n_functions, &allocator, &p.problem_);
        return p;
    }
#endif
    void take(Program& other) {
        program_ = other.program_;
        problem_ = other.problem_;
        status_ = other.status_;
        other.program_ = microjet_program{};
        other.status_ = MICROJET_ERR_LOAD;
    }

    microjet_program program_{};
    Problem problem_{};
    Status status_ = MICROJET_ERR_LOAD;
};

#if MICROJET_PMR
/**
 * An allocator over a std::pmr::memory_resource (a monotonic or pool resource, say):
 *   microjet::Pmr pool(&resource);
 *   auto rules = microjet::Program<microjet::Pmr>::parse(text, pool);
 * A memory resource reports failure by throwing; built without exceptions, that ends the program,
 * so give it an upstream that has room, or use an allocator that returns nullptr.
 */
class Pmr {
public:
    explicit Pmr(std::pmr::memory_resource* resource = std::pmr::get_default_resource()) : resource_(resource) {}
    void* allocate(std::size_t size) {
        if (size > static_cast<std::size_t>(-1) - head) return nullptr;
        auto* p = static_cast<unsigned char*>(resource_->allocate(size + head, alignof(std::max_align_t)));
        std::memcpy(p, &size, sizeof size); // deallocate needs the size back
        return p + head;
    }
    void deallocate(void* ptr) {
        auto* p = static_cast<unsigned char*>(ptr) - head;
        std::size_t size;
        std::memcpy(&size, p, sizeof size);
        resource_->deallocate(p, size + head, alignof(std::max_align_t));
    }

private:
    static constexpr std::size_t head = alignof(std::max_align_t) > sizeof(std::size_t) ? alignof(std::max_align_t) : sizeof(std::size_t);
    std::pmr::memory_resource* resource_;
};
#endif

#if MICROJET_LOAD_JSON
/** Load rule text into `buf`, as Program<>::parse: one rule in a fixed buffer. */
inline Program<> parse(std::string_view text, void* buf, std::size_t size, const Function* functions = nullptr, int n_functions = 0) {
    return Program<>::parse(text, buf, size, functions, n_functions);
}
template <std::size_t N>
Program<> parse(std::string_view text, unsigned char (&buf)[N], const Function* functions = nullptr, int n_functions = 0) {
    return Program<>::parse(text, buf, N, functions, n_functions);
}
#endif

#if MICROJET_BYTECODE
/** Whether `data` is micro-jet bytecode rather than JSON text. */
inline bool is_bytecode(const void* data, std::size_t len) { return microjet_is_bytecode(data, len) != 0; }

/** The source hash bytecode was compiled from, to tell whether a rule changed without loading it. */
inline Result<std::uint64_t> bytecode_hash(const void* bytecode, std::size_t len) {
    std::uint64_t hash = 0;
    const Status s = microjet_bytecode_hash(bytecode, len, &hash);
    if (s != MICROJET_OK) return s;
    return hash;
}

/** Load bytecode or JSON text into `buf`, as Program<>::load_any. */
template <std::size_t N>
Program<> load_any(const void* data, std::size_t len, unsigned char (&buf)[N], const Function* functions = nullptr, int n_functions = 0) {
    return Program<>::load_any(data, len, buf, N, functions, n_functions);
}

/** Load bytecode into `buf`, as Program<>::from_bytecode. */
template <std::size_t N>
Program<> from_bytecode(const void* bytecode, std::size_t len, unsigned char (&buf)[N], const Function* functions = nullptr, int n_functions = 0) {
    return Program<>::from_bytecode(bytecode, len, buf, N, functions, n_functions);
}

#if MICROJET_LOAD_JSON
/**
 * Compile rule text to bytecode in `out` (see microjet_compile): the bytecode's size, or
 * MICROJET_ERR_LOAD (`problem` says why) or MICROJET_ERR_NO_MEMORY. `scratch` is where the rule
 * is loaded first. `functions` are the host functions the rule may call: only their names and
 * signatures go into the bytecode.
 */
inline Result<std::size_t> compile(std::string_view text, void* out, std::size_t out_size, void* scratch, std::size_t scratch_size,
                                   Problem* problem = nullptr, const Function* functions = nullptr, int n_functions = 0) {
    std::size_t len = 0;
    const Status s = microjet_compile_with(text.data(), text.size(), functions, n_functions, out, out_size, &len, scratch, scratch_size, problem);
    if (s != MICROJET_OK) return s;
    return len;
}
#endif
#endif

/**
 * One evaluation: its inputs, its outputs and its last error. Lists and strings the rule makes
 * live in its arena, and evaluating again reuses the space. A run of a Program<> lives in the part
 * of the program's buffer the program leaves free (one run at a time there), or in an arena of its
 * own; a run of a Program<Alloc> takes chunks from the program's allocator, and any number can
 * exist at once. A run is move-only and gives back what it took when it is destroyed.
 */
class Run {
public:
    template <class A>
    explicit Run(const Program<A>& program) : status_(microjet_begin(&run_, program.c())) {}
    template <class A>
    Run(const Program<A>& program, void* arena, std::size_t arena_size) : status_(microjet_begin_in(&run_, program.c(), arena, arena_size)) {}
    template <class A, std::size_t N>
    Run(const Program<A>& program, unsigned char (&arena)[N]) : Run(program, arena, N) {}

    Run(const Run&) = delete;
    Run& operator=(const Run&) = delete;
    Run(Run&& other) noexcept : run_(other.run_), status_(other.status_) {
        other.run_ = microjet_run{};
        other.status_ = MICROJET_ERR_LOAD;
    }
    Run& operator=(Run&& other) noexcept {
        if (this != &other) {
            microjet_end(&run_);
            run_ = other.run_;
            status_ = other.status_;
            other.run_ = microjet_run{};
            other.status_ = MICROJET_ERR_LOAD;
        }
        return *this;
    }
    ~Run() { microjet_end(&run_); }

    /** MICROJET_OK, or why the run could not start (the arena is too small, the program didn't load). */
    Status status() const { return status_; }

    Status set(std::string_view input, bool value) { return microjet_set_bool(&run_, index(input), value); }
    template <class T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool>, int> = 0>
    Status set(std::string_view input, T value) {
        return microjet_set_int(&run_, index(input), static_cast<std::int64_t>(value));
    }
    template <class T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
    Status set(std::string_view input, T value) {
        return microjet_set_double(&run_, index(input), static_cast<double>(value));
    }
    /** A string input: copied into the arena. */
    Status set(std::string_view input, std::string_view value) { return microjet_set_string(&run_, index(input), value.data(), value.size()); }
    Status set(std::string_view input, const char* value) { return set(input, std::string_view(value)); }
    /** Inputs from a JSON object, as the other runtimes take them. */
    Status set_json(std::string_view inputs) { return microjet_set_inputs_json(&run_, inputs.data(), inputs.size()); }

    /**
     * Forget every input and output and free the arena space they used. Call it before each
     * round of inputs in a run that is fed strings, lists or records forever, so its memory
     * stays flat.
     */
    Status reset() { return microjet_reset(&run_); }

    /** Evaluate. Unset inputs take their default, or fail with MICROJET_ERR_MISSING_INPUT; see error(). */
    Status eval() { return microjet_eval(&run_); }

    Result<bool> get_bool(std::string_view output) const {
        int v = 0;
        const Status s = microjet_get_bool(&run_, out(output), &v);
        return s == MICROJET_OK ? Result<bool>(v != 0) : Result<bool>(s);
    }
    Result<std::int64_t> get_int(std::string_view output) const {
        std::int64_t v = 0;
        const Status s = microjet_get_int(&run_, out(output), &v);
        return s == MICROJET_OK ? Result<std::int64_t>(v) : Result<std::int64_t>(s);
    }
    /** An int output may be read as a double. */
    Result<double> get_double(std::string_view output) const {
        double v = 0;
        const Status s = microjet_get_double(&run_, out(output), &v);
        return s == MICROJET_OK ? Result<double>(v) : Result<double>(s);
    }
    /** A string output; it points into the arena and is valid until the next eval(). */
    Result<std::string_view> get_string(std::string_view output) const {
        const char* v = nullptr;
        std::size_t len = 0;
        const Status s = microjet_get_string(&run_, out(output), &v, &len);
        return s == MICROJET_OK ? Result<std::string_view>(std::string_view(v, len)) : Result<std::string_view>(s);
    }

    /** Every output as a JSON object, NUL-terminated; MICROJET_ERR_NO_MEMORY if buf is too small (*len says how much it needs). */
    Status outputs_json(char* buf, std::size_t size, std::size_t* len = nullptr) const { return microjet_get_outputs_json(&run_, buf, size, len); }
    template <std::size_t N>
    Status outputs_json(char (&buf)[N], std::size_t* len = nullptr) const {
        return outputs_json(buf, N, len);
    }

    /** The last error, or "" (always "" without MICROJET_ERROR_STRINGS). */
    const char* error() const { return microjet_run_error(&run_); }

    /** The C run, for the C API (record fields, for one). */
    microjet_run* c() { return &run_; }
    const microjet_run* c() const { return &run_; }

private:
    int index(std::string_view name) const {
        return run_.program ? Program<>::find(run_.program, name, microjet_input_count, microjet_input_name) : -1;
    }
    int out(std::string_view name) const {
        return run_.program ? Program<>::find(run_.program, name, microjet_output_count, microjet_output_name) : -1;
    }

    microjet_run run_{};
    Status status_;
};

/**
 * Everything in one call, like evaluate() in the C++ runtime: inputs as a JSON object in, outputs
 * as a JSON object out, evaluated in the program's buffer (or its allocator). On an error `outputs` gets the message
 * instead.
 */
template <class A>
Status evaluate(const Program<A>& program, std::string_view inputs, char* outputs, std::size_t outputs_size) {
    return microjet_evaluate_json(program.c(), inputs.data(), inputs.size(), outputs, outputs_size);
}
template <class A, std::size_t N>
Status evaluate(const Program<A>& program, std::string_view inputs, char (&outputs)[N]) {
    return evaluate(program, inputs, outputs, N);
}

/** A status as text: "ok", "load error", "buffer too small", ... */
inline const char* status_name(Status status) { return microjet_status_name(status); }

}  // namespace microjet

#endif  // MICROJET_HPP
