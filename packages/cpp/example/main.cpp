#include <jet/jet.hpp>

#include <iostream>

int main() {
    auto rules = jet::Program::parse(R"({
        "jet": "0.1",
        "inputs": { "total": "int" },
        "steps": { "free": "total >= 500" },
        "outputs": ["free"]
    })");
    nlohmann::json out = rules.evaluate({{"total", 650}});
    std::cout << out.dump() << "\n";
    return out["free"] == true ? 0 : 1;
}
