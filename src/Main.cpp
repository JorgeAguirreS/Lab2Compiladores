#include "Diagnostic.hpp"
#include "Interpreter.hpp"
#include "Parser.hpp"
#include "Semantic.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <string_view>

using namespace minilang;
int main(int argc, char** argv) {
    std::string file;
    std::string_view mode;
    unsigned depth = 128;
    auto usage = [] {
        std::cerr << "usage: minilang [--ast | --check-only] [--max-depth N] file\n";
        return 64;
    };
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--ast" || arg == "--check-only") {
            if (!mode.empty()) return usage();
            mode = arg;
        } else if (arg == "--max-depth" && i + 1 < argc) {
            const std::string_view number(argv[++i]);
            const auto end = number.data() + number.size();
            const auto r = std::from_chars(number.data(), end, depth);
            if (r.ec != std::errc{} || r.ptr != end || depth == 0 || depth > 512) return usage();
        } else if (!arg.starts_with('-') && file.empty()) file = arg;
        else return usage();
    }
    if (file.empty()) return usage();
    std::ifstream source(file);
    if (!source) { std::cerr << file << ": cannot open source\n"; return 64; }
    try {
        Lexer lexer(source);
        auto program = Parser(lexer).program();
        if (mode == "--ast") program->dump(std::cout, 0);
        else {
            Semantic{}.check(*program);
            if (mode != "--check-only") Interpreter(std::cin, std::cout, depth).run(*program);
        }
    } catch (const ParseError& e) {
        std::cerr << file << ':' << e.loc.line << ':' << e.loc.column << ": P01: " << e.what() << '\n';
        return 1;
    } catch (const Diagnostic& e) {
        std::cerr << file << ':' << e.loc.line << ':' << e.loc.column << ": " << e.id << ": " << e.what() << '\n';
        return e.status;
    }
}
