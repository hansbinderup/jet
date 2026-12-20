#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <microjet/microjet.hpp>

std::string read_file(const char* path) {   // on a device, the rule arrives over the air
    std::ifstream file{path};
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// The i-th string in a JSON array of strings. Use your JSON library instead if you have one.
std::string arg(std::string_view args, int i) {
    std::string s;
    std::size_t at = 0;
    for (int k = 0; k <= i; ++k) {
        s.clear();
        at = args.find('"', at) + 1;
        for (; args[at] != '"'; ++at) s += args[at] == '\\' ? args[++at] : args[at];
        ++at;
    }
    return s;
}

// matches(text, regex): the arguments arrive as a JSON array, the result goes back as JSON.
int matches(void*, const char* args, std::size_t len, char* result, std::size_t size) {
    const std::string_view json(args, len);
    const bool found = std::regex_search(arg(json, 0), std::regex(arg(json, 1)));
    std::snprintf(result, size, "%s", found ? "true" : "false");
    return 0;   // nonzero fails the evaluation, with result as the message
}

static unsigned char buf[8192];

int main() {
    // Signatures are checked when the rule loads: a mismatch is a load error.
    static const microjet::Function functions[] = {{"matches", "string, string -> bool", matches, nullptr}};
    const auto rules = microjet::parse(read_file("signup.jet.json"), buf, functions, 1);
    if (!rules) return 1;

    char out[128];
    microjet::evaluate(rules, R"({"email": " Ada@Example.com ", "username": "ada_l"})", out);
    std::puts(out);   // {"valid":true,"email_ok":true,"username_ok":true}

    microjet::evaluate(rules, R"({"email": "ada@example", "username": "Ada L"})", out);
    std::puts(out);   // {"valid":false,"email_ok":false,"username_ok":false}
}
