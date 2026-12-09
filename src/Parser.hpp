#pragma once

#include <charconv>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include "Ast.hpp"
#include "Lexer.hpp"

namespace minilang {

// Syntax error with the position of the offending token.
class ParseError : public std::runtime_error {
public:
    ParseError(SourceLocation loc, const std::string& msg)
        : std::runtime_error(msg), loc(loc)
    {}

    SourceLocation loc;
};

// Recursive descent parser that builds the AST. Grammar (EBNF, LL(1)):
//
//   program     → item* EOF
//   item        → function | statement
//   function    → "func" returnType IDENT "(" [ params ] ")" block
//   params      → param ( "," param )*
//   param       → type IDENT
//   type        → "int" | "bool"
//   returnType  → type | "void"
//   block       → "{" statement* "}"
//   statement   → varDecl | simpleStmt | ifStmt | whileStmt | forStmt
//               | returnStmt | printStmt | readStmt | block
//   varDecl     → type IDENT [ "=" expr ] ";"
//   simpleStmt  → IDENT ( "=" expr | "(" [ args ] ")" ) ";"
//   ifStmt      → "if" "(" expr ")" block [ "else" ( ifStmt | block ) ]
//   whileStmt   → "while" "(" expr ")" block
//   forStmt     → "for" "(" [ forInit ] ";" [ expr ] ";" [ forUpdate ] ")" block
//   forInit     → type IDENT "=" expr | IDENT "=" expr
//   forUpdate   → IDENT "=" expr
//   returnStmt  → "return" [ expr ] ";"
//   printStmt   → "print" expr ";"
//   readStmt    → "read" IDENT ";"
//   expr        → orExpr
//   orExpr      → andExpr ( "||" andExpr )*
//   andExpr     → equality ( "&&" equality )*
//   equality    → relational ( ( "==" | "!=" ) relational )*
//   relational  → additive ( ( "<" | "<=" | ">" | ">=" ) additive )*
//   additive    → term ( ( "+" | "-" ) term )*
//   term        → unary ( ( "*" | "/" ) unary )*
//   unary       → ( "-" | "!" ) unary | primary
//   primary     → NUMBER | "true" | "false" | IDENT [ "(" [ args ] ")" ] | "(" expr ")"
//   args        → expr ( "," expr )*
//
// Each non-terminal is one method and returns the node it recognised.
// `tok_` is the lookahead token. Optional parts are nullptr in the node.
class Parser {
public:
    explicit Parser(Lexer& lexer) : lexer_(lexer) { next(); }

    std::unique_ptr<Program> program() {
        SourceLocation loc = tok_.loc;
        std::vector<std::unique_ptr<Node>> items;
        while (tok_.kind != Tok::Eof) items.push_back(item());
        return std::make_unique<Program>(loc, std::move(items));
    }

private:
    // ---- helpers ----------------------------------------------------
    void next() { tok_ = lexer_.nextToken(); }
    bool accept(Tok k) { if (tok_.kind != k) return false; next(); return true; }
    Token expect(Tok k, const char* what) {
        if (tok_.kind != k) error(std::string("expected ") + what);
        Token t = tok_;
        next();
        return t;
    }
    [[noreturn]] void error(const std::string& msg) {
        throw ParseError(tok_.loc, msg + ", found " + describe(tok_));
    }

    static std::string describe(const Token& t) {
        if (t.kind == Tok::Eof) return "end of file";
        if (t.kind == Tok::Unknown) return "invalid character '" + t.text + "'";
        return "'" + t.text + "'";
    }

    int toInt(const Token& t) {
        std::int32_t value{};
        const auto end = t.text.data() + t.text.size();
        if (const auto r = std::from_chars(t.text.data(), end, value); r.ec != std::errc{} || r.ptr != end)
            throw ParseError(t.loc, "integer literal '" + t.text + "' is too large");
        return value;
    }

    // ---- declarations -----------------------------------------------
    std::unique_ptr<Node> item() {
        if (tok_.kind == Tok::KwFunc) return function();
        return statement();
    }

    std::unique_ptr<FunctionDecl> function() {
        SourceLocation loc = expect(Tok::KwFunc, "'func'").loc;
        TypeKind ret = returnType();
        std::string name = expect(Tok::Ident, "function name").text;
        expect(Tok::LParen, "'('");
        std::vector<std::unique_ptr<Param>> params;
        if (tok_.kind != Tok::RParen) {
            do params.push_back(param()); while (accept(Tok::Comma));
        }
        expect(Tok::RParen, "parameter or ')'");
        auto body = block();
        return std::make_unique<FunctionDecl>(loc, ret, std::move(name), std::move(params), std::move(body));
    }

    std::unique_ptr<Param> param() {
        SourceLocation loc = tok_.loc;
        TypeKind t = type();
        std::string name = expect(Tok::Ident, "parameter name").text;
        return std::make_unique<Param>(loc, t, std::move(name));
    }

    TypeKind type() {
        if (accept(Tok::KwInt)) return TypeKind::Int;
        if (accept(Tok::KwBool)) return TypeKind::Bool;
        error("expected a type");
    }
    TypeKind returnType() { return accept(Tok::KwVoid) ? TypeKind::Void : type(); }

    // ---- statements -------------------------------------------------
    std::unique_ptr<Block> block() {
        SourceLocation loc = expect(Tok::LBrace, "'{'").loc;
        std::vector<StmtPtr> stmts;
        while (tok_.kind != Tok::RBrace && tok_.kind != Tok::Eof) stmts.push_back(statement());
        expect(Tok::RBrace, "'}'");
        return std::make_unique<Block>(loc, std::move(stmts));
    }

    StmtPtr statement() {
        switch (tok_.kind) {
            case Tok::KwInt:
            case Tok::KwBool:   return varDecl();
            case Tok::Ident:    return simpleStmt();
            case Tok::KwIf:     return ifStmt();
            case Tok::KwWhile:  return whileStmt();
            case Tok::KwFor:    return forStmt();
            case Tok::KwReturn: return returnStmt();
            case Tok::KwPrint:  return printStmt();
            case Tok::KwRead:   return readStmt();
            case Tok::LBrace:   return block();
            default:            error("expected a statement");
        }
    }

    StmtPtr varDecl() {
        SourceLocation loc = tok_.loc;
        TypeKind t = type();
        std::string name = expect(Tok::Ident, "variable name").text;
        ExprPtr init;                                   // nullptr if there is no "= expr"
        if (accept(Tok::Assign)) init = expr();
        expect(Tok::Semi, "';'");
        return std::make_unique<VarDecl>(loc, t, std::move(name), std::move(init));
    }

    StmtPtr simpleStmt() {                              // IDENT ( "=" expr | "(" [args] ")" ) ";"
        Token id = expect(Tok::Ident, "identifier");
        StmtPtr stmt;
        if (accept(Tok::Assign)) {
            ExprPtr value = expr();
            stmt = std::make_unique<Assign>(id.loc, id.text, std::move(value));
        } else {
            stmt = std::make_unique<CallStmt>(id.loc, callRest(id));
        }
        expect(Tok::Semi, "';'");
        return stmt;
    }

    StmtPtr ifStmt();

    StmtPtr whileStmt() {
        SourceLocation loc = expect(Tok::KwWhile, "'while'").loc;
        expect(Tok::LParen, "'('");
        ExprPtr cond = expr();
        expect(Tok::RParen, "')'");
        auto body = block();
        return std::make_unique<While>(loc, std::move(cond), std::move(body));
    }

    StmtPtr forStmt() {
        SourceLocation loc = expect(Tok::KwFor, "'for'").loc;
        expect(Tok::LParen, "'('");
        StmtPtr init;   if (tok_.kind != Tok::Semi)   init = forInit();
        expect(Tok::Semi, "';'");
        ExprPtr cond;   if (tok_.kind != Tok::Semi)   cond = expr();
        expect(Tok::Semi, "';'");
        StmtPtr update; if (tok_.kind != Tok::RParen) update = forUpdate();
        expect(Tok::RParen, "')'");
        auto body = block();
        return std::make_unique<For>(loc, std::move(init), std::move(cond), std::move(update), std::move(body));
    }

    StmtPtr forInit() {                                 // type IDENT "=" expr | IDENT "=" expr
        SourceLocation loc = tok_.loc;
        if (tok_.kind == Tok::KwInt || tok_.kind == Tok::KwBool) {
            TypeKind t = type();
            std::string name = expect(Tok::Ident, "variable name").text;
            expect(Tok::Assign, "'='");
            ExprPtr init = expr();
            return std::make_unique<VarDecl>(loc, t, std::move(name), std::move(init));
        }
        return forUpdate();
    }

    StmtPtr forUpdate() {                               // IDENT "=" expr
        Token id = expect(Tok::Ident, "identifier");
        expect(Tok::Assign, "'='");
        ExprPtr value = expr();
        return std::make_unique<Assign>(id.loc, id.text, std::move(value));
    }

    StmtPtr returnStmt() {
        SourceLocation loc = expect(Tok::KwReturn, "'return'").loc;
        ExprPtr value;
        if (tok_.kind != Tok::Semi) value = expr();
        expect(Tok::Semi, "';'");
        return std::make_unique<Return>(loc, std::move(value));
    }

    StmtPtr printStmt() {
        SourceLocation loc = expect(Tok::KwPrint, "'print'").loc;
        ExprPtr e = expr();
        expect(Tok::Semi, "';'");
        return std::make_unique<Print>(loc, std::move(e));
    }

    StmtPtr readStmt() {
        SourceLocation loc = expect(Tok::KwRead, "'read'").loc;
        std::string name = expect(Tok::Ident, "variable name").text;
        expect(Tok::Semi, "';'");
        return std::make_unique<Read>(loc, std::move(name));
    }

    // ---- expressions (precedence: || < && < ==,!= < <,<=,>,>= < +,- < *,/ < unary)
    ExprPtr expr() { return orExpr(); }

    ExprPtr orExpr() {
        SourceLocation loc = tok_.loc;
        ExprPtr lhs = andExpr();
        while (accept(Tok::OrOr)) {
            ExprPtr rhs = andExpr();
            lhs = std::make_unique<BinaryExpr>(loc, BinaryOp::Or, std::move(lhs), std::move(rhs));
        }
        return lhs;
    }

    ExprPtr andExpr() {
        SourceLocation loc = tok_.loc;
        ExprPtr lhs = equality();
        while (accept(Tok::AndAnd)) {
            ExprPtr rhs = equality();
            lhs = std::make_unique<BinaryExpr>(loc, BinaryOp::And, std::move(lhs), std::move(rhs));
        }
        return lhs;
    }

    ExprPtr equality() {
        SourceLocation loc = tok_.loc;
        ExprPtr lhs = relational();
        while (tok_.kind == Tok::EqEq || tok_.kind == Tok::Ne) {
            BinaryOp op = tok_.kind == Tok::EqEq ? BinaryOp::Eq : BinaryOp::Ne;
            next();
            ExprPtr rhs = relational();
            lhs = std::make_unique<BinaryExpr>(loc, op, std::move(lhs), std::move(rhs));
        }
        return lhs;
    }

    ExprPtr relational() {
        SourceLocation loc = tok_.loc;
        ExprPtr lhs = additive();
        while (tok_.kind == Tok::Lt || tok_.kind == Tok::Le || tok_.kind == Tok::Gt || tok_.kind == Tok::Ge) {
            BinaryOp op = tok_.kind == Tok::Lt ? BinaryOp::Lt : tok_.kind == Tok::Le ? BinaryOp::Le
                        : tok_.kind == Tok::Gt ? BinaryOp::Gt : BinaryOp::Ge;
            next();
            ExprPtr rhs = additive();
            lhs = std::make_unique<BinaryExpr>(loc, op, std::move(lhs), std::move(rhs));
        }
        return lhs;
    }

    ExprPtr additive();

    ExprPtr term() {
        SourceLocation loc = tok_.loc;
        ExprPtr lhs = unary();
        while (tok_.kind == Tok::Star || tok_.kind == Tok::Slash) {
            BinaryOp op = tok_.kind == Tok::Star ? BinaryOp::Mul : BinaryOp::Div;
            next();
            ExprPtr rhs = unary();
            lhs = std::make_unique<BinaryExpr>(loc, op, std::move(lhs), std::move(rhs));
        }
        return lhs;
    }

    ExprPtr unary() {
        if (tok_.kind == Tok::Minus || tok_.kind == Tok::Bang) {
            Token op = tok_;
            next();
            ExprPtr operand = unary();
            return std::make_unique<UnaryExpr>(op.loc, op.kind == Tok::Minus ? UnaryOp::Neg : UnaryOp::Not,
                                               std::move(operand));
        }
        return primary();
    }

    ExprPtr primary() {
        Token t = tok_;
        switch (t.kind) {
            case Tok::Number:  next(); return std::make_unique<IntLiteral>(t.loc, toInt(t));
            case Tok::KwTrue:  next(); return std::make_unique<BoolLiteral>(t.loc, true);
            case Tok::KwFalse: next(); return std::make_unique<BoolLiteral>(t.loc, false);
            case Tok::Ident:
                next();
                if (tok_.kind == Tok::LParen) return callRest(t);          // call
                return std::make_unique<IdentExpr>(t.loc, t.text);         // variable
            case Tok::LParen: {
                next();
                ExprPtr inner = expr();                                    // parentheses leave no trace
                expect(Tok::RParen, "')'");
                return inner;
            }
            default: error("expected an expression");
        }
    }

    // IDENT already consumed; here starts "(" [ args ] ")"
    std::unique_ptr<CallExpr> callRest(const Token& callee) {
        expect(Tok::LParen, "'('");
        std::vector<ExprPtr> args;
        if (tok_.kind != Tok::RParen) {
            do args.push_back(expr()); while (accept(Tok::Comma));
        }
        expect(Tok::RParen, "')'");
        return std::make_unique<CallExpr>(callee.loc, callee.text, std::move(args));
    }

    Lexer& lexer_;
    Token tok_;
};

} // namespace minilang
