#include <jet/bytecode.hpp>

#include <fstream>
#include <iostream>
#include <sstream>

int main() {
    // Compile on the server or in your build; devices load the file with microjet_load_bytecode.
    std::stringstream text;
    text << std::ifstream("shipping.jet.json").rdbuf();
    const std::string rules = text.str();

    const std::vector<std::uint8_t> bytes = jet::to_bytecode(rules);
    std::ofstream("shipping.jetb", std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    std::cout << "shipping.jetb: " << bytes.size() << " bytes\n";   // shipping.jetb: 372 bytes

    // Compile for the device's micro-jet build. A rule it can't run fails here, not on the device.
    try {
        jet::to_bytecode(rules, jet::Target::numeric);
    } catch (const jet::Error& e) {
        std::cout << e.problem.code << ": " << e.problem.message << "\n";   // unsupported: the target has no strings ...
    }
}
