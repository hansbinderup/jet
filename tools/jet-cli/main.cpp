// jet-cli: the Jet command line tool.
//
//   jet-cli compile rule.jet.json              writes rule.jetb, micro-jet bytecode
//   jet-cli compile rule.jet.json -o out.jetb
//   jet-cli compile rule.jet.json -f 'matches=string, string -> bool'   a host function the rule calls
//   jet-cli help [command]
//
// One command for now; validating rules and running them on inputs from files fit here later.
//
// compile loads and checks the rule with micro-jet itself, built with every feature, so the
// bytecode is exactly what micro-jet would have built from the JSON. A device built without a
// feature the rule needs refuses the bytecode with "unsupported". The JSON rule stays the source:
// keep it, and use the source hash printed here (bytes 12 to 19 of the bytecode) to find it again.
#include <microjet.hpp>

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

struct Command {
    const char* name;
    const char* args;
    const char* summary;
    int (*run)(int argc, char** argv);
};

int compile(int argc, char** argv);
int help(int argc, char** argv);

const Command commands[] = {
    {"compile", "<rule.jet.json> [-o <out.jetb>] [-f 'name=signature' ...]",
     "check a rule and write its micro-jet bytecode (default: rule.jetb); -f declares a host function it calls", compile},
    {"help", "[command]", "show this help, or one command's", help},
};

const Command* find(const char* name) {
    for (const auto& c : commands)
        if (std::strcmp(c.name, name) == 0) return &c;
    return nullptr;
}

int usage(const Command& c) {
    std::fprintf(stderr, "usage: jet-cli %s %s\n", c.name, c.args);
    return 2;
}

int help(int argc, char** argv) {
    if (argc > 0) {
        if (const Command* c = find(argv[0])) {
            std::printf("jet-cli %s %s\n  %s\n", c->name, c->args, c->summary);
            return 0;
        }
        std::fprintf(stderr, "jet-cli: unknown command '%s'\n", argv[0]);
        return 2;
    }
    std::printf("jet-cli: the Jet command line tool\n\nusage: jet-cli <command> [arguments]\n\n");
    for (const auto& c : commands) std::printf("  %-9s %s\n", c.name, c.summary);
    return 0;
}

bool read_file(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// rule.jet.json -> rule.jetb
std::string bytecode_path(std::string path) {
    for (const std::string ext : {".jet.json", ".json"}) {
        if (path.size() > ext.size() && path.compare(path.size() - ext.size(), ext.size(), ext) == 0) {
            path.resize(path.size() - ext.size());
            break;
        }
    }
    return path + ".jetb";
}

// Host functions are only declared when compiling: the device calls its own.
int never_called(void*, const char*, std::size_t, char* out, std::size_t size) {
    std::snprintf(out, size, "not callable while compiling");
    return 1;
}

int compile(int argc, char** argv) {
    std::string in_path, out_path;
    std::vector<std::string> names, signatures;
    for (int i = 0; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-o" && i + 1 < argc) out_path = argv[++i];
        else if (arg == "-f" && i + 1 < argc) {
            const std::string decl = argv[++i];
            const auto eq = decl.find('=');
            if (eq == std::string::npos) return usage(*find("compile"));
            names.push_back(decl.substr(0, eq));
            signatures.push_back(decl.substr(eq + 1));
        }
        else if (in_path.empty() && arg[0] != '-') in_path = arg;
        else return usage(*find("compile"));
    }
    if (in_path.empty()) return usage(*find("compile"));
    if (out_path.empty()) out_path = bytecode_path(in_path);

    std::string text;
    if (!read_file(in_path, text)) {
        std::fprintf(stderr, "%s: cannot read\n", in_path.c_str());
        return 1;
    }

    std::vector<microjet::Function> functions;
    for (std::size_t k = 0; k < names.size(); ++k) functions.push_back({names[k].c_str(), signatures[k].c_str(), never_called, nullptr});

    // The rule is loaded into scratch first; both buffers grow until it fits.
    std::vector<unsigned char> scratch(64 * 1024 + text.size() * 8), out(16 * 1024);
    microjet::Problem problem{};
    microjet::Result<std::size_t> len = MICROJET_ERR_NO_MEMORY;
    for (int tries = 0; tries < 12; ++tries) {
        len = microjet::compile(text, out.data(), out.size(), scratch.data(), scratch.size(), &problem, functions.data(),
                                static_cast<int>(functions.size()));
        if (len.status() != MICROJET_ERR_NO_MEMORY) break;
        scratch.resize(scratch.size() * 2);
        out.resize(out.size() * 2);
    }
    if (!len) {
        char why[512];
        microjet_problem_format(&problem, why, sizeof why);
        std::fprintf(stderr, "%s: %s\n", in_path.c_str(), len.status() == MICROJET_ERR_LOAD ? why : microjet_status_name(len.status()));
        return 1;
    }

    std::ofstream o(out_path, std::ios::binary);
    o.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(*len));
    if (!o) {
        std::fprintf(stderr, "%s: cannot write\n", out_path.c_str());
        return 1;
    }
    std::printf("%s: %zu bytes, source hash %016" PRIx64 "\n", out_path.c_str(), *len, microjet_source_hash(text.data(), text.size()));
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::strcmp(argv[1], "-h") == 0 || std::strcmp(argv[1], "--help") == 0) {
        help(0, nullptr);
        return argc < 2 ? 2 : 0;
    }
    const Command* c = find(argv[1]);
    if (!c) {
        std::fprintf(stderr, "jet-cli: unknown command '%s' (see jet-cli help)\n", argv[1]);
        return 2;
    }
    return c->run(argc - 2, argv + 2);
}
