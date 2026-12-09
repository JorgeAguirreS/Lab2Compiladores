#include "Parser.hpp"
#include <iostream>
#include <sstream>

int main() {
    using namespace minilang;
    std::istringstream source("// line one\n  total = (11);\n");
    Lexer lexer(source);
    const auto program = Parser(lexer).program();
    if (program->items.size() == 1 && program->items[0]->kind() == NodeKind::Assign) {
        const auto& assign = static_cast<const Assign&>(*program->items[0]);
        const auto literal = assign.value->loc();
        const auto stmt = assign.loc();
        if (stmt.line == 2 && stmt.column == 3 && assign.value->kind() == NodeKind::IntLiteral &&
            literal.line == 2 && literal.column == 12 && static_cast<const IntLiteral&>(*assign.value).value == 11)
            return 0;
    }
    std::cerr << "expected Assign at 2:3 with IntLiteral(11) at 2:12\n";
    return 1;
}
