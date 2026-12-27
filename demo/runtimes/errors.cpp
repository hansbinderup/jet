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
    // A broken rule fails when it loads, so it can be rejected on upload.
    try {
        const auto rules = jet::Program::parse(read_file("typo.jet.json"));
    } catch (const jet::Error& e) {
        std::cout << "rejected: " << e.what() << '\n';   // rejected: steps.fee, column 4: unknown name 'totl'
    }

    // A valid rule can still fail on bad input while it runs.
    try {
        const auto split = jet::Program::parse(read_file("split.jet.json"));
        for (const jet::Json& inputs : {jet::Json{{"bill", 100}, {"people", 4}}, jet::Json{{"bill", 100}, {"people", 0}}}) {
            try {
                std::cout << split.evaluate(inputs).dump() << '\n';   // {"share":25}
            } catch (const jet::RuntimeError& e) {
                std::cout << "failed: " << e.what() << '\n';         // failed: division by zero
            }
        }
    } catch (const jet::Error& e) {
        std::cout << "rejected: " << e.what() << '\n';
    }
}
