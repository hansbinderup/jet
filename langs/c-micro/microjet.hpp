// micro-jet for C++: a thin C++17 layer over microjet.h. No exceptions, no RTTI, no heap:
// the app owns every buffer, as in C, and errors come back as statuses.
//
//   static unsigned char buf[8192];
//   auto rules = microjet::Program::parse(text, buf);
//   if (!rules) printf("%s\n", rules.problem().message);
//
//   microjet::Run run(rules);
//   run.set("temp", 21.5);
//   if (run.eval() == MICROJET_OK) fan = run.get_int("fan").value_or(0);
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

/** A loaded, checked rule. Load once, evaluate many times. Its contents live at the start of the buffer it was loaded into. */
class Program {
public:
    Program() = default;

    /**
     * Load rule text into `buf`, which must outlive the program: the program stays at its start,
     * and runs use the rest. `functions` (host functions, see microjet.h) must outlive the
     * program too.
     */
    static Program parse(std::string_view text, void* buf, std::size_t size, const Function* functions = nullptr, int n_functions = 0) {
        Program p;
        p.status_ = microjet_load_json_with(&p.program_, text.data(), text.size(), functions, n_functions, buf, size, &p.problem_);
        return p;
    }

    template <std::size_t N>
    static Program parse(std::string_view text, unsigned char (&buf)[N], const Function* functions = nullptr, int n_functions = 0) {
        return parse(text, buf, N, functions, n_functions);
    }

    bool ok() const { return status_ == MICROJET_OK; }
    explicit operator bool() const { return ok(); }
    /** MICROJET_ERR_LOAD (see problem()) or MICROJET_ERR_NO_MEMORY (the buffer is too small) if it didn't load. */
    Status status() const { return status_; }
    /** Why the rule didn't load: code, path, line, column, message, hint. */
    const Problem& problem() const { return problem_; }
    /** problem() as one line: "steps.total, column 12: unknown name 'qty'". */
    std::size_t describe(char* buf, std::size_t size) const { return microjet_problem_format(&problem_, buf, size); }

    /** Bytes at the start of the buffer the program keeps, and the least arena a run needs before any lists or strings. */
    std::size_t size() const { return microjet_program_size(&program_); }
    std::size_t run_size() const { return microjet_run_size(&program_); }

    int input_count() const { return microjet_input_count(&program_); }
    int output_count() const { return microjet_output_count(&program_); }
    /** An input's or output's index, or -1. */
    int input(std::string_view name) const { return find(name, microjet_input_count, microjet_input_name); }
    int output(std::string_view name) const { return find(name, microjet_output_count, microjet_output_name); }
    const char* input_name(int i) const { return microjet_input_name(&program_, i); }
    const char* output_name(int i) const { return microjet_output_name(&program_, i); }
    Type input_type(int i) const { return microjet_input_type(&program_, i); }
    Type output_type(int i) const { return microjet_output_type(&program_, i); }

    /** The C program, for the C API. */
    const microjet_program* c() const { return &program_; }

private:
    int find(std::string_view name, int (*count)(const microjet_program*), const char* (*name_of)(const microjet_program*, int)) const {
        for (int i = 0; i < count(&program_); ++i)
            if (name == name_of(&program_, i)) return i;
        return -1;
    }

    microjet_program program_{};
    Problem problem_{};
    Status status_ = MICROJET_ERR_LOAD;
};

/**
 * One evaluation: its inputs, its outputs and its last error. It lives in the part of the
 * program's buffer the program leaves free, or in an arena of its own; lists and strings the
 * rule makes live there too, and evaluating again reuses the space. The program's buffer holds
 * one run at a time: give runs that must exist together arenas of their own.
 */
class Run {
public:
    explicit Run(const Program& program) : program_(&program), status_(microjet_begin(&run_, program.c())) {}
    Run(const Program& program, void* arena, std::size_t arena_size)
        : program_(&program), status_(microjet_begin_in(&run_, program.c(), arena, arena_size)) {}
    template <std::size_t N>
    Run(const Program& program, unsigned char (&arena)[N]) : Run(program, arena, N) {}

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
    int index(std::string_view name) const { return program_->input(name); }
    int out(std::string_view name) const { return program_->output(name); }

    const Program* program_;
    microjet_run run_{};
    Status status_;
};

/**
 * Everything in one call, like evaluate() in the C++ runtime: inputs as a JSON object in, outputs
 * as a JSON object out, evaluated in the program's buffer. On an error `outputs` gets the message
 * instead.
 */
inline Status evaluate(const Program& program, std::string_view inputs, char* outputs, std::size_t outputs_size) {
    return microjet_evaluate_json(program.c(), inputs.data(), inputs.size(), outputs, outputs_size);
}
template <std::size_t N>
Status evaluate(const Program& program, std::string_view inputs, char (&outputs)[N]) {
    return evaluate(program, inputs, outputs, N);
}

/** A status as text: "ok", "load error", "buffer too small", ... */
inline const char* status_name(Status status) { return microjet_status_name(status); }

}  // namespace microjet

#endif  // MICROJET_HPP
