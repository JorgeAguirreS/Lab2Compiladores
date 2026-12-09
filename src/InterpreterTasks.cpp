#include "Interpreter.hpp"
#include "Diagnostic.hpp"

namespace minilang {
void Environment::assign(const std::string& name, Value value, SourceLocation) {
    auto* binding = find(name);
    if (!binding) throw std::logic_error("unvalidated assignment");
    *binding = value;
}

Value Interpreter::logical(const BinaryExpr& b, Environment& env) {
    const bool lhs = std::get<bool>(eval(*b.left, env));
    if (b.op == BinaryOp::And && !lhs) return false;
    if (b.op == BinaryOp::Or && lhs) return true;
    return std::get<bool>(eval(*b.right, env));
}

ExecResult Interpreter::blockContents(const Block& b, Environment& env) {
    for (const auto& stmt : b.stmts) {
        const auto result = execute(*stmt, env);
        if (result.flow == Flow::Return) return result;
    }
    return {};
}
} // namespace minilang
