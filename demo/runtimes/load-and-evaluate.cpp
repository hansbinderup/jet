#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <jet/jet.hpp>

using nlohmann::json;

json read_json(const std::filesystem::path& path) {
    std::ifstream file{path};
    return json::parse(file);
}

// Evaluate as often as you like. Bad inputs throw jet::RuntimeError.
std::optional<json> shipping(const jet::Program& rules, const json& inputs) {
    try {
        return rules.evaluate(inputs);
    } catch (const jet::RuntimeError& e) {
        std::cerr << "evaluation failed: " << e.what() << '\n';
        return std::nullopt;
    }
}

int main() {
    // Load once: parses and type-checks the rule. Takes nlohmann::json, or text via Program::parse.
    // A broken rule throws jet::Error here.
    std::optional<jet::Program> rules;
    try {
        rules.emplace(read_json("shipping.jet.json"));
    } catch (const jet::Error& e) {
        std::cerr << "rule rejected: " << e.what() << '\n';
        return 1;
    }

    const json basket = json::array({{{"price", 120.5}, {"qty", 2}}, {{"price", 30}, {"qty", 1}}});

    if (auto out = shipping(*rules, {{"orders", basket}, {"country", "SE"}}))
        std::cout << out->dump() << '\n';   // {"fee":39,"total":271.0}
    if (auto out = shipping(*rules, {{"orders", basket}, {"country", "US"}, {"is_member", true}}))
        std::cout << out->dump() << '\n';   // {"fee":0,"total":271.0}
}
