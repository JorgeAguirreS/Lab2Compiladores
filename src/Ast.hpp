// AST node classes for MiniLang.
//
//   Node                      base: kind() and loc()
//   ├── Expr                  IntLiteral BoolLiteral IdentExpr UnaryExpr BinaryExpr CallExpr
//   ├── Stmt                  VarDecl Assign CallStmt Print Read If While For Return Block
//   ├── Decl                  FunctionDecl Param
//   └── Program               root
//
// Nodes are immutable data: public const fields, children owned through
// std::unique_ptr, optional children are nullptr. The only operation declared
// here is the virtual `dump`; other operations are Visitors (Visitor.hpp).
#pragma once
#include <cassert>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>
#include "SourceLocation.hpp"

namespace minilang {

enum class TypeKind { Int, Bool, Void };
enum class UnaryOp  { Neg, Not };
enum class BinaryOp { Add, Sub, Mul, Div, Lt, Le, Gt, Ge, Eq, Ne, And, Or };

enum class NodeKind {
    // expressions
    IntLiteral, BoolLiteral, IdentExpr, UnaryExpr, BinaryExpr, CallExpr,
    // statements
    VarDecl, Assign, CallStmt, Print, Read, If, While, For, Return, Block,
    // declarations and root
    FunctionDecl, Param, Program
};

inline const char* toString(TypeKind t) {
    switch (t) { case TypeKind::Int: return "int"; case TypeKind::Bool: return "bool"; case TypeKind::Void: return "void"; }
    return "?";
}
inline const char* toString(UnaryOp op) { return op == UnaryOp::Neg ? "-" : "!"; }
inline const char* toString(BinaryOp op) {
    static const char* names[] = {"+", "-", "*", "/", "<", "<=", ">", ">=", "==", "!=", "&&", "||"};
    return names[static_cast<int>(op)];
}

inline std::ostream& pad(std::ostream& os, int n) { return os << std::string(static_cast<std::size_t>(n), ' '); }

// ---------------------------------------------------------------- base
class Node {
public:
    virtual ~Node() = default;
    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;

    NodeKind kind() const { return kind_; }
    SourceLocation loc() const { return loc_; }

    template <class T> bool is() const { return kind_ == T::Kind; }
    template <class T> const T& as() const {
        assert(is<T>());
        return static_cast<const T&>(*this);
    }

    virtual void dump(std::ostream& os, int indent) const = 0;   // virtual operation

protected:
    Node(NodeKind kind, SourceLocation loc) : kind_(kind), loc_(loc) {}

private:
    const NodeKind kind_;
    const SourceLocation loc_;
};

class Expr : public Node { protected: using Node::Node; };
class Stmt : public Node { protected: using Node::Node; };
class Decl : public Node { protected: using Node::Node; };

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
class Block;
class Param;
class CallExpr;

// ---------------------------------------------------------------- expressions
class IntLiteral final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::IntLiteral;
    const int value;

    IntLiteral(SourceLocation loc, int value) : Expr(Kind, loc), value(value) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Int " << value << '\n';
    }
};

class BoolLiteral final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::BoolLiteral;
    const bool value;

    BoolLiteral(SourceLocation loc, bool value) : Expr(Kind, loc), value(value) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Bool " << (value ? "true" : "false") << '\n';
    }
};

class IdentExpr final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::IdentExpr;
    const std::string name;

    IdentExpr(SourceLocation loc, std::string name) : Expr(Kind, loc), name(std::move(name)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Ident " << name << '\n';
    }
};

class UnaryExpr final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::UnaryExpr;
    const UnaryOp op;
    const ExprPtr operand;

    UnaryExpr(SourceLocation loc, UnaryOp op, ExprPtr operand)
        : Expr(Kind, loc), op(op), operand(std::move(operand)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Unary " << toString(op) << '\n';
        operand->dump(os, indent + 2);
    }
};

class BinaryExpr final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::BinaryExpr;
    const BinaryOp op;
    const ExprPtr left;
    const ExprPtr right;

    BinaryExpr(SourceLocation loc, BinaryOp op, ExprPtr left, ExprPtr right)
        : Expr(Kind, loc), op(op), left(std::move(left)), right(std::move(right)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Binary " << toString(op) << '\n';
        left->dump(os, indent + 2);
        right->dump(os, indent + 2);
    }
};

class CallExpr final : public Expr {
public:
    static constexpr NodeKind Kind = NodeKind::CallExpr;
    const std::string callee;
    const std::vector<ExprPtr> args;

    CallExpr(SourceLocation loc, std::string callee, std::vector<ExprPtr> args)
        : Expr(Kind, loc), callee(std::move(callee)), args(std::move(args)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Call " << callee << '\n';
        for (const auto& a : args) a->dump(os, indent + 2);
    }
};

// ---------------------------------------------------------------- statements
class VarDecl final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::VarDecl;
    const TypeKind type;
    const std::string name;
    const ExprPtr init;                 // nullptr if there is no initializer

    VarDecl(SourceLocation loc, TypeKind type, std::string name, ExprPtr init)
        : Stmt(Kind, loc), type(type), name(std::move(name)), init(std::move(init)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "VarDecl " << toString(type) << ' ' << name << '\n';
        if (init) init->dump(os, indent + 2);
    }
};

class Assign final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::Assign;
    const std::string name;
    const ExprPtr value;

    Assign(SourceLocation loc, std::string name, ExprPtr value)
        : Stmt(Kind, loc), name(std::move(name)), value(std::move(value)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Assign " << name << '\n';
        value->dump(os, indent + 2);
    }
};

class CallStmt final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::CallStmt;
    const std::unique_ptr<CallExpr> call;

    CallStmt(SourceLocation loc, std::unique_ptr<CallExpr> call)
        : Stmt(Kind, loc), call(std::move(call)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "CallStmt\n";
        call->dump(os, indent + 2);
    }
};

class Print final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::Print;
    const ExprPtr expr;

    Print(SourceLocation loc, ExprPtr expr) : Stmt(Kind, loc), expr(std::move(expr)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Print\n";
        expr->dump(os, indent + 2);
    }
};

class Read final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::Read;
    const std::string name;

    Read(SourceLocation loc, std::string name) : Stmt(Kind, loc), name(std::move(name)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Read " << name << '\n';
    }
};

class Block final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::Block;
    const std::vector<StmtPtr> stmts;

    Block(SourceLocation loc, std::vector<StmtPtr> stmts)
        : Stmt(Kind, loc), stmts(std::move(stmts)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Block\n";
        for (const auto& s : stmts) s->dump(os, indent + 2);
    }
};

class If final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::If;
    const ExprPtr cond;
    const std::unique_ptr<Block> thenBlock;
    const StmtPtr elseBranch;           // Block, nested If or nullptr

    If(SourceLocation loc, ExprPtr cond, std::unique_ptr<Block> thenBlock, StmtPtr elseBranch)
        : Stmt(Kind, loc), cond(std::move(cond)), thenBlock(std::move(thenBlock)),
          elseBranch(std::move(elseBranch)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "If\n";
        cond->dump(os, indent + 2);
        thenBlock->dump(os, indent + 2);
        if (elseBranch) elseBranch->dump(os, indent + 2);
    }
};

class While final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::While;
    const ExprPtr cond;
    const std::unique_ptr<Block> body;

    While(SourceLocation loc, ExprPtr cond, std::unique_ptr<Block> body)
        : Stmt(Kind, loc), cond(std::move(cond)), body(std::move(body)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "While\n";
        cond->dump(os, indent + 2);
        body->dump(os, indent + 2);
    }
};

class For final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::For;
    const StmtPtr init;                 // VarDecl, Assign or nullptr
    const ExprPtr cond;                 // nullptr = always true
    const StmtPtr update;               // Assign or nullptr
    const std::unique_ptr<Block> body;

    For(SourceLocation loc, StmtPtr init, ExprPtr cond, StmtPtr update, std::unique_ptr<Block> body)
        : Stmt(Kind, loc), init(std::move(init)), cond(std::move(cond)),
          update(std::move(update)), body(std::move(body)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "For\n";
        if (init)   init->dump(os, indent + 2);   else pad(os, indent + 2) << "<none>\n";
        if (cond)   cond->dump(os, indent + 2);   else pad(os, indent + 2) << "<none>\n";
        if (update) update->dump(os, indent + 2); else pad(os, indent + 2) << "<none>\n";
        body->dump(os, indent + 2);
    }
};

class Return final : public Stmt {
public:
    static constexpr NodeKind Kind = NodeKind::Return;
    const ExprPtr value;                // nullptr in `return;`

    Return(SourceLocation loc, ExprPtr value) : Stmt(Kind, loc), value(std::move(value)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Return\n";
        if (value) value->dump(os, indent + 2);
    }
};

// ---------------------------------------------------------------- declarations and root
class Param final : public Decl {
public:
    static constexpr NodeKind Kind = NodeKind::Param;
    const TypeKind type;
    const std::string name;

    Param(SourceLocation loc, TypeKind type, std::string name)
        : Decl(Kind, loc), type(type), name(std::move(name)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Param " << toString(type) << ' ' << name << '\n';
    }
};

class FunctionDecl final : public Decl {
public:
    static constexpr NodeKind Kind = NodeKind::FunctionDecl;
    const TypeKind returnType;
    const std::string name;
    const std::vector<std::unique_ptr<Param>> params;
    const std::unique_ptr<Block> body;

    FunctionDecl(SourceLocation loc, TypeKind returnType, std::string name,
                 std::vector<std::unique_ptr<Param>> params, std::unique_ptr<Block> body)
        : Decl(Kind, loc), returnType(returnType), name(std::move(name)),
          params(std::move(params)), body(std::move(body)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Func " << toString(returnType) << ' ' << name << '\n';
        for (const auto& p : params) p->dump(os, indent + 2);
        body->dump(os, indent + 2);
    }
};

class Program final : public Node {
public:
    static constexpr NodeKind Kind = NodeKind::Program;
    const std::vector<std::unique_ptr<Node>> items;   // FunctionDecl or Stmt

    Program(SourceLocation loc, std::vector<std::unique_ptr<Node>> items)
        : Node(Kind, loc), items(std::move(items)) {}

    void dump(std::ostream& os, int indent) const override {
        pad(os, indent) << "Program\n";
        for (const auto& it : items) it->dump(os, indent + 2);
    }
};

} // namespace minilang
