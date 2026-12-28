// The work an evaluation counts (SPEC.md, "Work"). Spliced into jet.hpp by the generator.
// jet:ide-only:begin
#pragma once
#include "value.hpp"
// jet:ide-only:end

namespace jet::detail {

inline bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

/** The code points in the first `bytes` bytes of s. */
inline std::int64_t code_points(const std::string& s, std::size_t bytes) {
    std::int64_t n = 0;
    for (std::size_t i = 0; i < bytes; ++i)
        if (!is_continuation(s[i])) ++n;
    return n;
}

[[noreturn]] inline void too_much_work(std::int64_t limit) { fail(msg::too_much_work(limit)); }

/** What an evaluation may still do, and what is counted for each kind of thing. */
struct Work {
    static constexpr std::int64_t per_text = @@WORK_TEXT@@;  // characters

    std::int64_t left;
    std::int64_t limit;
    /** How chains of map and filter are evaluated; see eval_direct(). */
    enum { Direct, InDirect, WithLists } chains = Direct;

    void spend(std::int64_t n) {
        left -= n;
        if (left < 0) too_much_work(limit);
    }

    /** What a text counts. */
    static std::int64_t of(const std::string& s) {
        return s.size() < static_cast<std::size_t>(per_text) ? 0 : code_points(s, s.size()) / per_text;
    }
    void text(const std::string& s) {
        if (s.size() >= static_cast<std::size_t>(per_text)) spend(of(s));
    }
    void items(const Items& xs) { spend(static_cast<std::int64_t>(xs.size())); }
    void texts(const Items& xs) {
        items(xs);
        for (const Value& x : xs) text(x.as_string());
    }
    /** A json value that leaves the rule. */
    void json(const Json& j) {
        if (j.is_string()) {
            text(j.string());
        } else if (j.is_array()) {
            spend(static_cast<std::int64_t>(j.size()));
            for (const Json& x : j) json(x);
        } else if (j.is_object()) {
            spend(static_cast<std::int64_t>(j.size()));
            for (const JsonMember& m : j.items()) {
                text(m.key);
                json(m.value);
            }
        }
    }
};

}  // namespace jet::detail
