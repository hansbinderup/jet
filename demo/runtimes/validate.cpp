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
    // validate never throws: it returns every problem, so an editor can mark them all.
    const auto problems = jet::validate_text(read_file("typo.jet.json"));

    for (const auto& p : problems) {
        std::cout << p.path << ':' << p.line << ':' << p.column << ' ' << p.code << ": "
                  << p.message << " (" << p.hint << ")\n";
    }
    // steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
    // steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
}
