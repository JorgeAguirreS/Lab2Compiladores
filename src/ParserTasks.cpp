#include "Parser.hpp"
#include "Diagnostic.hpp"

namespace minilang {

StmtPtr Parser::ifStmt() {
    SourceLocation loc = expect(Tok::KwIf, "'if'").loc;
    expect(Tok::LParen, "'('");
    ExprPtr cond = expr();
    expect(Tok::RParen, "')'");
    auto thenBlock = block();
    StmtPtr elseBranch;
    if (accept(Tok::KwElse)) {
        if (tok_.kind == Tok::KwIf) elseBranch = ifStmt();
        else elseBranch = block();
    }
    return std::make_unique<If>(loc, std::move(cond), std::move(thenBlock), std::move(elseBranch));
}

ExprPtr Parser::additive() {
    SourceLocation loc = tok_.loc;
    ExprPtr lhs = term();
    while (tok_.kind == Tok::Plus || tok_.kind == Tok::Minus) {
        BinaryOp op = tok_.kind == Tok::Plus ? BinaryOp::Add : BinaryOp::Sub;
        next();
        ExprPtr rhs = term();
        lhs = std::make_unique<BinaryExpr>(loc, op, std::move(lhs), std::move(rhs));
    }
    return lhs;
}

} // namespace minilang
