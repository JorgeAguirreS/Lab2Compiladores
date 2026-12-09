#pragma once
#include "Ast.hpp"
#include <optional>
#include <unordered_map>

namespace minilang {
struct Symbol {
    TypeKind type;                              // variable type or function result type
    const FunctionDecl* function = nullptr;     // non-null only for function symbols
};

class Semantic {
public:
    void check(const Program&);
private:
    using Scope = std::unordered_map<std::string, Symbol>;
    std::vector<Scope> scopes_;
    std::optional<TypeKind> returnType_;
    void declare(const std::string&, Symbol, SourceLocation, const char* duplicate = "S02");
    const Symbol* lookup(const std::string&) const;
    TypeKind variable(const std::string&, SourceLocation, const char* notVariable = "S01") const;
    TypeKind expression(const Expr&);
    TypeKind call(const CallExpr&, bool valueRequired);
    void condition(const Expr&);
    void statement(const Stmt&);
    void blockContents(const Block&);
    void function(const FunctionDecl&);
    void checkReturn(const Return&);
};
} // namespace minilang
