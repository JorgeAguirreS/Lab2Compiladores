#include "Semantic.hpp"
#include "Diagnostic.hpp"

namespace minilang {
namespace {
template<class Scopes> struct ScopeGuard {
    explicit ScopeGuard(Scopes& scopes) : scopes_(scopes) { scopes_.emplace_back(); }
    ~ScopeGuard() { scopes_.pop_back(); }
    ScopeGuard(const ScopeGuard&) = delete;
private:
    Scopes& scopes_;
};
} // namespace

void Semantic::check(const Program& p) {
    scopes_.clear();
    returnType_.reset();
    ScopeGuard global(scopes_);
    for (const auto& item : p.items) {
        if (item->kind() == NodeKind::FunctionDecl) function(static_cast<const FunctionDecl&>(*item));
        else statement(static_cast<const Stmt&>(*item));
    }
}

TypeKind Semantic::variable(const std::string& name, SourceLocation loc, const char* notVariable) const {
    const auto* s = lookup(name);
    if (!s) semanticError(loc, "S01", "undeclared identifier");
    if (s->function) semanticError(loc, notVariable, "expected a variable");
    return s->type;
}

void Semantic::function(const FunctionDecl& f) {
    declare(f.name, {f.returnType, &f}, f.loc(), "S19");
    ScopeGuard frame(scopes_);
    returnType_ = f.returnType;
    for (const auto& p : f.params) declare(p->name, {p->type}, p->loc());
    blockContents(*f.body);  // same lexical scope as parameters
    returnType_.reset();
}

TypeKind Semantic::expression(const Expr& e) {
    using enum TypeKind;
    switch (e.kind()) {
        case NodeKind::IntLiteral: return Int;
        case NodeKind::BoolLiteral: return Bool;
        case NodeKind::IdentExpr: return variable(static_cast<const IdentExpr&>(e).name, e.loc());
        case NodeKind::CallExpr: return call(static_cast<const CallExpr&>(e), true);
        case NodeKind::UnaryExpr: {
            const auto& n = static_cast<const UnaryExpr&>(e);
            const auto type = n.op == UnaryOp::Neg ? Int : Bool;
            if (expression(*n.operand) != type) semanticError(e.loc(), "S09", "wrong unary operand type");
            return type;
        }
        case NodeKind::BinaryExpr: {
            const auto& n = static_cast<const BinaryExpr&>(e);
            const auto lhs = expression(*n.left);
            const auto rhs = expression(*n.right);
            using enum BinaryOp;
            switch (n.op) {
                case Add: case Sub: case Mul: case Div:
                    if (lhs != Int || rhs != Int) semanticError(e.loc(), "S05", "expected int operands");
                    return Int;
                case Lt: case Le: case Gt: case Ge:
                    if (lhs != Int || rhs != Int) semanticError(e.loc(), "S06", "expected int operands");
                    return Bool;
                case Eq: case Ne:
                    if (lhs != rhs) semanticError(e.loc(), "S07", "expected matching operand types");
                    return Bool;
                case And: case Or:
                    if (lhs != Bool || rhs != Bool) semanticError(e.loc(), "S08", "expected bool operands");
                    return Bool;
            }
            break;
        }
        default: break;
    }
    throw std::logic_error("non-expression in expression position");
}

void Semantic::blockContents(const Block& b) {
    for (const auto& s : b.stmts) statement(*s);
}

void Semantic::statement(const Stmt& s) {
    using enum NodeKind;
    switch (s.kind()) {
        case VarDecl: {
            const auto& n = static_cast<const minilang::VarDecl&>(s);
            if (n.init && expression(*n.init) != n.type)
                semanticError(s.loc(), "S03", "initializer type does not match declaration");
            declare(n.name, {n.type}, s.loc());
            break;
        }
        case Assign: {
            const auto& n = static_cast<const minilang::Assign&>(s);
            const auto expected = variable(n.name, s.loc(), "S04");
            if (expression(*n.value) != expected) semanticError(s.loc(), "S04", "assignment type does not match");
            break;
        }
        case Block: {
            ScopeGuard block(scopes_);
            blockContents(static_cast<const minilang::Block&>(s));
            break;
        }
        case If: {
            const auto& n = static_cast<const minilang::If&>(s);
            condition(*n.cond);
            statement(*n.thenBlock);
            if (n.elseBranch) statement(*n.elseBranch);
            break;
        }
        case While: {
            const auto& n = static_cast<const minilang::While&>(s);
            condition(*n.cond);
            statement(*n.body);
            break;
        }
        case For: {
            const auto& n = static_cast<const minilang::For&>(s);
            ScopeGuard header(scopes_);
            if (n.init) statement(*n.init);
            if (n.cond) condition(*n.cond);
            if (n.update) statement(*n.update);
            statement(*n.body);
            break;
        }
        case Print: expression(*static_cast<const minilang::Print&>(s).expr); break;
        case Read: {
            const auto& n = static_cast<const minilang::Read&>(s);
            if (variable(n.name, s.loc(), "S11") != TypeKind::Int)
                semanticError(s.loc(), "S11", "read requires an int variable");
            break;
        }
        case CallStmt: call(*static_cast<const minilang::CallStmt&>(s).call, false); break;
        case Return: checkReturn(static_cast<const minilang::Return&>(s)); break;
        default: throw std::logic_error("non-statement in statement position");
    }
}
} // namespace minilang
