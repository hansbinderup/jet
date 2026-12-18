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
    // A broken rule fails when it loads, so it can be rejected on upload.
    try {
        const jet::Program rules{read_json("typo.jet.json")};
    } catch (const jet::Error& e) {
        std::cout << "rejected: " << e.what() << '\n';   // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A valid rule can still fail on bad input while it runs.
    const jet::Program split{read_json("split.jet.json")};
    std::cout << split.evaluate({{"bill", 100}, {"people", 4}}).dump() << '\n';   // {"share":25}
    try {
        split.evaluate({{"bill", 100}, {"people", 0}});
    } catch (const jet::RuntimeError& e) {
        std::cout << "failed: " << e.what() << '\n';     // failed: division by zero
    }
}
