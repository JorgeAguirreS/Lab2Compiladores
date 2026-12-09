#pragma once
#include "Ast.hpp"
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <variant>

namespace minilang {
using Value = std::variant<std::int32_t, bool>;
enum class Flow { Normal, Return };
struct ExecResult {
    Flow flow = Flow::Normal;
    std::optional<Value> value;
};

struct Environment {
    Environment* parent;
    std::unordered_map<std::string, Value> locals;
    Value* find(const std::string&);
    void assign(const std::string&, Value, SourceLocation);
};

class Interpreter {
public:
    Interpreter(std::istream& input, std::ostream& output, unsigned maxDepth = 128)
        : input_(input), output_(output), maxDepth_(maxDepth) {}
    // Precondition: the Program has passed Semantic::check (or is a known-valid fixture).
    void run(const Program&);
private:
    Value eval(const Expr&, Environment&);
    Value binary(const BinaryExpr&, Environment&);
    Value logical(const BinaryExpr&, Environment&);
    ExecResult execute(const Stmt&, Environment&);
    ExecResult blockContents(const Block&, Environment&);
    std::optional<Value> call(const CallExpr&, Environment&);
    Environment global_{nullptr, {}};
    std::unordered_map<std::string, const FunctionDecl*> functions_;
    std::istream& input_;
    std::ostream& output_;
    unsigned maxDepth_;
    unsigned depth_ = 0;
};
} // namespace minilang
