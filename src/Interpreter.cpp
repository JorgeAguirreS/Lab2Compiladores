#include "Interpreter.hpp"
#include "Diagnostic.hpp"
#include <charconv>
#include <istream>
#include <limits>
#include <string_view>

namespace minilang {
namespace {
std::int32_t checked(std::int64_t value, SourceLocation loc) {
    if (value < std::numeric_limits<std::int32_t>::min() ||
        value > std::numeric_limits<std::int32_t>::max())
        runtimeError(loc, "R04", "integer overflow");
    return static_cast<std::int32_t>(value);
}
Value readInt(std::istream& in, SourceLocation loc) {
    std::string word;
    if (!(in >> word)) runtimeError(loc, "R02", "read expected a decimal int");
    std::string_view token(word);
    if (token.starts_with('+')) {
        token.remove_prefix(1);
        if (token.empty() || token.front() < '0' || token.front() > '9')
            runtimeError(loc, "R02", "read expected a decimal int");
    }
    std::int32_t value{};
    const auto r = std::from_chars(token.data(), token.data() + token.size(), value);
    if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
        runtimeError(loc, "R02", "read expected a decimal int");
    return value;
}
struct DepthGuard {
    unsigned& depth;
    explicit DepthGuard(unsigned& depth) : depth(depth) { ++depth; }
    ~DepthGuard() { --depth; }
};
} // namespace

void Interpreter::run(const Program& p) {
    global_.locals.clear();
    functions_.clear();
    for (const auto& item : p.items) {
        if (item->kind() == NodeKind::FunctionDecl) {
            const auto& f = static_cast<const FunctionDecl&>(*item);
            functions_.emplace(f.name, &f);
        } else {
            execute(static_cast<const Stmt&>(*item), global_);
        }
    }
}

Value* Environment::find(const std::string& name) {
    for (auto* scope = this; scope; scope = scope->parent)
        if (auto found = scope->locals.find(name); found != scope->locals.end()) return &found->second;
    return nullptr;
}

Value Interpreter::eval(const Expr& e, Environment& env) {
    switch (e.kind()) {
        case NodeKind::IntLiteral: return static_cast<std::int32_t>(static_cast<const IntLiteral&>(e).value);
        case NodeKind::BoolLiteral: return static_cast<const BoolLiteral&>(e).value;
        case NodeKind::IdentExpr: {
            const auto* v = env.find(static_cast<const IdentExpr&>(e).name);
            if (!v) throw std::logic_error("unvalidated identifier");
            return *v;
        }
        case NodeKind::CallExpr: {
            auto value = call(static_cast<const CallExpr&>(e), env);
            if (!value) throw std::logic_error("unvalidated void expression");
            return *value;
        }
        case NodeKind::UnaryExpr: {
            const auto& n = static_cast<const UnaryExpr&>(e);
            const Value v = eval(*n.operand, env);
            if (n.op == UnaryOp::Not) return !std::get<bool>(v);
            return checked(-std::int64_t{std::get<std::int32_t>(v)}, e.loc());
        }
        case NodeKind::BinaryExpr: return binary(static_cast<const BinaryExpr&>(e), env);
        default: throw std::logic_error("non-expression in expression position");
    }
}

Value Interpreter::binary(const BinaryExpr& b, Environment& env) {
    using enum BinaryOp;
    if (b.op == And || b.op == Or) return logical(b, env);
    const auto lhs = eval(*b.left, env);
    const auto rhs = eval(*b.right, env);
    if (b.op == Eq) return lhs == rhs;
    if (b.op == Ne) return lhs != rhs;
    const std::int64_t l = std::get<std::int32_t>(lhs);
    const std::int64_t r = std::get<std::int32_t>(rhs);
    switch (b.op) {
        case Add: return checked(l + r, b.loc());
        case Sub: return checked(l - r, b.loc());
        case Mul: return checked(l * r, b.loc());
        case Div:
            if (r == 0) runtimeError(b.loc(), "R01", "division by zero");
            return checked(l / r, b.loc());
        case Lt: return l < r;
        case Le: return l <= r;
        case Gt: return l > r;
        case Ge: return l >= r;
        default: throw std::logic_error("unhandled binary operator");
    }
}

std::optional<Value> Interpreter::call(const CallExpr& c, Environment& caller) {
    const auto& f = *functions_.at(c.callee);
    std::vector<Value> args;
    for (const auto& arg : c.args) args.push_back(eval(*arg, caller));
    if (depth_ >= maxDepth_) runtimeError(c.loc(), "R03", "call depth exceeded");
    DepthGuard guard(depth_);
    Environment frame{&global_, {}};
    for (std::size_t i = 0; i < args.size(); ++i) frame.locals.emplace(f.params[i]->name, args[i]);
    const auto result = blockContents(*f.body, frame);
    if (f.returnType != TypeKind::Void && !result.value)
        runtimeError(c.loc(), "R05", "non-void function did not return a value");
    return result.value;
}

ExecResult Interpreter::execute(const Stmt& s, Environment& env) {
    using enum NodeKind;
    switch (s.kind()) {
        case VarDecl: {
            const auto& n = static_cast<const minilang::VarDecl&>(s);
            const auto val = n.init ? eval(*n.init, env) :
                (n.type == TypeKind::Int ? Value{std::int32_t{0}} : Value{false});
            env.locals.emplace(n.name, val);
            break;
        }
        case Assign: {
            const auto& n = static_cast<const minilang::Assign&>(s);
            env.assign(n.name, eval(*n.value, env), s.loc());
            break;
        }
        case Block: {
            Environment inner{&env, {}};
            return blockContents(static_cast<const minilang::Block&>(s), inner);
        }
        case If: {
            const auto& n = static_cast<const minilang::If&>(s);
            if (std::get<bool>(eval(*n.cond, env))) return execute(*n.thenBlock, env);
            if (n.elseBranch) return execute(*n.elseBranch, env);
            break;
        }
        case While: {
            const auto& n = static_cast<const minilang::While&>(s);
            while (std::get<bool>(eval(*n.cond, env))) {
                const auto result = execute(*n.body, env);
                if (result.flow == Flow::Return) return result;
            }
            break;
        }
        case For: {
            const auto& n = static_cast<const minilang::For&>(s);
            Environment header{&env, {}};
            if (n.init) execute(*n.init, header);
            while (!n.cond || std::get<bool>(eval(*n.cond, header))) {
                const auto result = execute(*n.body, header);
                if (result.flow == Flow::Return) return result;
                if (n.update) execute(*n.update, header);
            }
            break;
        }
        case Return: {
            const auto& n = static_cast<const minilang::Return&>(s);
            return {Flow::Return, n.value ? std::optional<Value>{eval(*n.value, env)} : std::nullopt};
        }
        case Print: {
            const auto value = eval(*static_cast<const minilang::Print&>(s).expr, env);
            if (const auto* b = std::get_if<bool>(&value)) output_ << (*b ? "true" : "false");
            else output_ << std::get<std::int32_t>(value);
            output_ << '\n';
            break;
        }
        case Read: {
            const auto& n = static_cast<const minilang::Read&>(s);
            env.assign(n.name, readInt(input_, s.loc()), s.loc());
            break;
        }
        case CallStmt: call(*static_cast<const minilang::CallStmt&>(s).call, env); break;
        default: throw std::logic_error("non-statement in statement position");
    }
    return {};
}
} // namespace minilang
