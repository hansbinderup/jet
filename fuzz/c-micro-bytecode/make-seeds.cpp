// Compiles every seed rule to bytecode, as starting points for the bytecode fuzzer:
//   make-seeds <seed dir> <out dir>
// Each seed is a rule in the shared fuzz format (fuzz/README.md); the ones micro-jet compiles
// are written to <out dir> as bytecode, under the same name.
#define MICROJET_IMPLEMENTATION
#include <microjet.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

static int no_call(void*, const char*, std::size_t, char*, std::size_t) { return 1; }
static const microjet_function functions[] = {
    {"limit", "double, double, double -> double", no_call, nullptr},
    {"count_keys", "json -> int", no_call, nullptr},
    {"bad_result", "int -> int", no_call, nullptr},
    {"boom", "int -> int", no_call, nullptr},
};
alignas(16) static unsigned char scratch[1 << 20];
static unsigned char code[1 << 16];

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: make-seeds <seed dir> <out dir>\n");
        return 2;
    }
    fs::create_directories(argv[2]);
    int written = 0;
    for (const auto& entry : fs::directory_iterator(argv[1])) {
        std::ifstream in(entry.path(), std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const std::string text = bytes.substr(0, bytes.find('\0'));
        std::size_t len = 0;
        microjet_problem problem;
        if (microjet_compile_with(text.data(), text.size(), functions, 4, code, sizeof code, &len, scratch, sizeof scratch, &problem) !=
            MICROJET_OK)
            continue;
        std::ofstream(fs::path(argv[2]) / entry.path().filename(), std::ios::binary).write(reinterpret_cast<char*>(code), len);
        ++written;
    }
    std::printf("%d bytecode seeds in %s\n", written, argv[2]);
    return 0;
}
