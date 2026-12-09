#pragma once
#include <stdexcept>
#include "Ast.hpp"

namespace minilang {

// An operation over the AST that returns an R. The node classes do not change.
template <class R>
class Visitor {
public:
    virtual ~Visitor() = default;

    // Dispatch: one switch on kind(), written once
    R visit(const Node& n) {
        switch (n.kind()) {
            case NodeKind::IntLiteral:   return visitIntLiteral(n.as<IntLiteral>());
            case NodeKind::BoolLiteral:  return visitBoolLiteral(n.as<BoolLiteral>());
            case NodeKind::IdentExpr:    return visitIdentExpr(n.as<IdentExpr>());
            case NodeKind::UnaryExpr:    return visitUnaryExpr(n.as<UnaryExpr>());
            case NodeKind::BinaryExpr:   return visitBinaryExpr(n.as<BinaryExpr>());
            case NodeKind::CallExpr:     return visitCallExpr(n.as<CallExpr>());
            case NodeKind::VarDecl:      return visitVarDecl(n.as<VarDecl>());
            case NodeKind::Assign:       return visitAssign(n.as<Assign>());
            case NodeKind::CallStmt:     return visitCallStmt(n.as<CallStmt>());
            case NodeKind::Print:        return visitPrint(n.as<Print>());
            case NodeKind::Read:         return visitRead(n.as<Read>());
            case NodeKind::If:           return visitIf(n.as<If>());
            case NodeKind::While:        return visitWhile(n.as<While>());
            case NodeKind::For:          return visitFor(n.as<For>());
            case NodeKind::Return:       return visitReturn(n.as<Return>());
            case NodeKind::Block:        return visitBlock(n.as<Block>());
            case NodeKind::FunctionDecl: return visitFunctionDecl(n.as<FunctionDecl>());
            case NodeKind::Param:        return visitParam(n.as<Param>());
            case NodeKind::Program:      return visitProgram(n.as<Program>());
        }
        throw std::logic_error("unknown node kind");
    }

    // One operation per concrete node: if an operation misses one, it does not compile
    virtual R visitIntLiteral(const IntLiteral&) = 0;
    virtual R visitBoolLiteral(const BoolLiteral&) = 0;
    virtual R visitIdentExpr(const IdentExpr&) = 0;
    virtual R visitUnaryExpr(const UnaryExpr&) = 0;
    virtual R visitBinaryExpr(const BinaryExpr&) = 0;
    virtual R visitCallExpr(const CallExpr&) = 0;
    virtual R visitVarDecl(const VarDecl&) = 0;
    virtual R visitAssign(const Assign&) = 0;
    virtual R visitCallStmt(const CallStmt&) = 0;
    virtual R visitPrint(const Print&) = 0;
    virtual R visitRead(const Read&) = 0;
    virtual R visitIf(const If&) = 0;
    virtual R visitWhile(const While&) = 0;
    virtual R visitFor(const For&) = 0;
    virtual R visitReturn(const Return&) = 0;
    virtual R visitBlock(const Block&) = 0;
    virtual R visitFunctionDecl(const FunctionDecl&) = 0;
    virtual R visitParam(const Param&) = 0;
    virtual R visitProgram(const Program&) = 0;
};

} // namespace minilang
