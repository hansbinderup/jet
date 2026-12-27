#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <regex>
#include <string>
#include <jet/jet.hpp>

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file{path};
    return {std::istreambuf_iterator<char>{file}, {}};
}

int main() {
    // The app supplies matches(text, regex). Arguments arrive as a JSON array.
    jet::Functions functions;
    functions.add("matches", "string, string -> bool", [](const jet::Json& args) -> jet::Json {
        const auto text = args[0].get<std::string>();
        const std::regex pattern{args[1].get<std::string>()};
        return std::regex_search(text, pattern);
    });

    // Signatures are checked when the rule loads, before anything runs: a mismatch
    // is a load error, like any other mistake in the rule (see Handle errors).
    const auto rules = jet::Program::parse(read_file("signup.jet.json"), functions);

    const auto ok = rules.evaluate({{"email", " Ada@Example.com "}, {"username", "ada_l"}});
    std::cout << ok.dump() << '\n';    // {"email_ok":true,"username_ok":true,"valid":true}

    const auto bad = rules.evaluate({{"email", "ada@example"}, {"username", "Ada L"}});
    std::cout << bad.dump() << '\n';   // {"email_ok":false,"username_ok":false,"valid":false}
}
