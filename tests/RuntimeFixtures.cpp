// Directly constructed, known-valid trees: independent of Parser and Semantic.
#include "Diagnostic.hpp"
#include "Interpreter.hpp"
#include <iostream>
#include <string_view>

using namespace minilang;
namespace {
constexpr SourceLocation pos{1, 1};
template<class Base, class... Children>
std::vector<std::unique_ptr<Base>> list(Children... children) {
    std::vector<std::unique_ptr<Base>> result;
    (result.push_back(std::move(children)), ...);
    return result;
}
ExprPtr number(int x) { return std::make_unique<IntLiteral>(pos, x); }
ExprPtr flag(bool x) { return std::make_unique<BoolLiteral>(pos, x); }
ExprPtr name(const char* s) { return std::make_unique<IdentExpr>(pos, s); }
ExprPtr binary(BinaryOp op, ExprPtr l, ExprPtr r) {
    return std::make_unique<BinaryExpr>(pos, op, std::move(l), std::move(r));
}
StmtPtr print(ExprPtr e) { return std::make_unique<Print>(pos, std::move(e)); }
StmtPtr set(const char* s, ExprPtr e) { return std::make_unique<Assign>(pos, s, std::move(e)); }
template<class... Stmts>
std::unique_ptr<Block> block(Stmts... stmts) {
    return std::make_unique<Block>(pos, list<Stmt>(std::move(stmts)...));
}
ExprPtr failIfEvaluated() {
    return binary(BinaryOp::Lt, binary(BinaryOp::Div, number(3), number(0)), number(2));
}
Program logical() {
    return Program(pos, list<Node>(print(binary(BinaryOp::And, flag(false), failIfEvaluated())),
                                  print(binary(BinaryOp::Or, flag(true), failIfEvaluated())),
                                  print(binary(BinaryOp::And, flag(true), flag(false))),
                                  print(binary(BinaryOp::Or, flag(false), flag(true)))));
}
Program assignment() {
    return Program(pos, list<Node>(
        std::make_unique<VarDecl>(pos, TypeKind::Int, "count", nullptr),
        std::make_unique<VarDecl>(pos, TypeKind::Bool, "ready", nullptr),
        print(name("count")), print(name("ready")),
        block(std::make_unique<VarDecl>(pos, TypeKind::Int, "count", number(6)),
              block(set("count", number(8)), set("ready", flag(true))), print(name("count"))),
        print(name("count")), print(name("ready"))));
}
Program flow() {
    auto f = std::make_unique<FunctionDecl>(pos, TypeKind::Int, "choose",
        list<Param>(std::make_unique<Param>(pos, TypeKind::Int, "n")),
        block(std::make_unique<While>(pos, flag(true),
                    block(block(std::make_unique<Return>(pos, name("n"))), print(number(9)))),
              print(number(10)), std::make_unique<Return>(pos, number(0))));
    auto call = std::make_unique<CallExpr>(pos, "choose", list<Expr>(number(17)));
    return Program(pos, list<Node>(std::move(f), print(std::move(call))));
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 64;
    const std::string_view which(argv[1]);
    Interpreter runner(std::cin, std::cout);
    try {
        if (which == "logic") runner.run(logical());
        else if (which == "assign") runner.run(assignment());
        else if (which == "flow") runner.run(flow());
        else return 64;
    } catch (const Diagnostic& d) {
        std::cerr << "fixture:" << d.loc.line << ':' << d.loc.column << ": " << d.id << ": " << d.what() << '\n';
        return d.status;
    }
}
