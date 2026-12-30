// Two libraries, each with its own release of the jet.hpp header, in one program. This file is
// compiled twice: as `ours` against the real header, and as `theirs` against a copy of another
// release, whose rules say "jet": "other". Without the inline namespace the linker would keep one
// of the two and use it for both.
#include <jet/jet.hpp>

#include <iostream>

#ifdef THEIRS
std::string theirs(const std::string& rules) {
#else
std::string theirs(const std::string& rules);
std::string ours(const std::string& rules) {
#endif
    try {
        return jet::Program::parse(rules).evaluate_text(R"({"a": 2})");
    } catch (const jet::Error& e) {
        return e.what();
    }
}

#ifndef THEIRS
int main() {
    const std::string rest = R"(", "inputs": {"a": "int"}, "steps": {"b": "a * 21"}, "outputs": ["b"]})";
    const std::string our_rule = R"({"jet": ")" + std::string(jet::VERSION) + rest, their_rule = R"({"jet": "other)" + rest;
    const std::string answer = R"({"b":42})";
    const bool ok = ours(our_rule) == answer && theirs(their_rule) == answer && ours(their_rule) != answer && theirs(our_rule) != answer;
    std::cout << "two releases in one program: " << (ok ? "each uses its own" : "mixed up") << "\n";
    return ok ? 0 : 1;
}
#endif
