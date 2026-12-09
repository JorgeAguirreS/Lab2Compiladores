#include "Semantic.hpp"
#include "Diagnostic.hpp"

namespace minilang {
void Semantic::declare(const std::string& name, Symbol symbol, SourceLocation loc, const char* duplicate) {
    auto& scope = scopes_.back();
    if (scope.find(name) != scope.end())
        semanticError(loc, duplicate, "duplicate declaration");
    scope.emplace(name, symbol);
}

const Symbol* Semantic::lookup(const std::string& name) const {
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
        const auto found = scope->find(name);
        if (found != scope->end()) return &found->second;
    }
    return nullptr;
}

void Semantic::condition(const Expr& e) {
    if (expression(e) != TypeKind::Bool)
        semanticError(e.loc(), "S10", "condition requires bool");
}

TypeKind Semantic::call(const CallExpr& c, bool valueRequired) {
    const auto* symbol = lookup(c.callee);
    if (!symbol) semanticError(c.loc(), "S01", "undeclared function");
    if (!symbol->function) semanticError(c.loc(), "S12", "expected a function");
    const auto& function = *symbol->function;
    if (c.args.size() != function.params.size())
        semanticError(c.loc(), "S13", "wrong number of arguments");
    for (std::size_t i = 0; i < c.args.size(); ++i) {
        if (expression(*c.args[i]) != function.params[i]->type)
            semanticError(c.args[i]->loc(), "S14", "argument type does not match parameter");
    }
    if (valueRequired && function.returnType == TypeKind::Void)
        semanticError(c.loc(), "S15", "void call cannot be used as a value");
    return function.returnType;
}

void Semantic::checkReturn(const Return& r) {
    if (!returnType_) semanticError(r.loc(), "S18", "return outside a function");
    if (!r.value) {
        if (*returnType_ != TypeKind::Void)
            semanticError(r.loc(), "S17", "return requires a value");
        return;
    }
    if (*returnType_ == TypeKind::Void || expression(*r.value) != *returnType_)
        semanticError(r.loc(), "S16", "return value does not match function result type");
}
} // namespace minilang
