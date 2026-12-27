#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <jet/jet.hpp>

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file{path};
    return {std::istreambuf_iterator<char>{file}, {}};
}

int main() {
    // Load once: parses and type-checks the rule.
    const auto rules = jet::Program::parse(read_file("shipping.jet.json"));   // throws jet::Error: see Handle errors

    // Evaluate as often as you like. Each call throws jet::RuntimeError on bad inputs.
    const jet::Json basket = jet::Json::array({{{"price", 120.5}, {"qty", 2}}, {{"price", 30}, {"qty", 1}}});

    const auto sweden = rules.evaluate({{"orders", basket}, {"country", "SE"}});
    std::cout << sweden.dump() << '\n';   // {"fee":39,"total":271.0}

    const auto member = rules.evaluate({{"orders", basket}, {"country", "US"}, {"is_member", true}});
    std::cout << member.dump() << '\n';   // {"fee":0,"total":271.0}
}
