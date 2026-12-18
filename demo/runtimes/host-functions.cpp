#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <string>
#include <jet/jet.hpp>

using nlohmann::json;

json read_json(const std::filesystem::path& path) {
    std::ifstream file{path};
    return json::parse(file);
}

int main() {
    // The app supplies matches(text, regex). Arguments arrive as a JSON array.
    jet::Functions functions;
    functions.add("matches", "string, string -> bool", [](const json& args) -> json {
        const auto text = args[0].get<std::string>();
        const std::regex pattern{args[1].get<std::string>()};
        return std::regex_search(text, pattern);
    });

    try {
        // Signatures are checked when the rule loads, before anything runs.
        const jet::Program rules{read_json("signup.jet.json"), functions};

        const auto ok = rules.evaluate({{"email", " Ada@Example.com "}, {"username", "ada_l"}});
        std::cout << ok.dump() << '\n';    // {"email_ok":true,"username_ok":true,"valid":true}

        const auto bad = rules.evaluate({{"email", "ada@example"}, {"username", "Ada L"}});
        std::cout << bad.dump() << '\n';   // {"email_ok":false,"username_ok":false,"valid":false}
    } catch (const jet::Error& e) {
        std::cerr << "rule rejected: " << e.what() << '\n';
        return 1;
    } catch (const jet::RuntimeError& e) {
        std::cerr << "evaluation failed: " << e.what() << '\n';
        return 1;
    }
}
