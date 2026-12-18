#include <filesystem>
#include <fstream>
#include <iostream>
#include <jet/jet.hpp>

using nlohmann::json;

json read_json(const std::filesystem::path& path) {
    std::ifstream file{path};
    return json::parse(file);
}

int main() {
    // Load once: parses and type-checks the rule. Takes nlohmann::json, or text via Program::parse.
    const jet::Program rules{read_json("shipping.jet.json")};   // throws jet::Error: see Handle errors

    // Evaluate as often as you like. Each call throws jet::RuntimeError on bad inputs.
    const json basket = json::array({{{"price", 120.5}, {"qty", 2}}, {{"price", 30}, {"qty", 1}}});

    const auto sweden = rules.evaluate({{"orders", basket}, {"country", "SE"}});
    std::cout << sweden.dump() << '\n';   // {"fee":39,"total":271.0}

    const auto member = rules.evaluate({{"orders", basket}, {"country", "US"}, {"is_member", true}});
    std::cout << member.dump() << '\n';   // {"fee":0,"total":271.0}
}
