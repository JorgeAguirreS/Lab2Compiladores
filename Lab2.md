---
title: "Lab 2: MiniLang AST, Semantic Analysis, and Interpretation"
lang: en
---

# Lab 2: MiniLang AST, Semantic Analysis, and Interpretation

**Compiladores I (CCC501) · UNITEC · Q4 2026 · Units 3–5**

This is **ungraded practice**. There is **no submission**. Run the public tests
for your own feedback. The separate Workspace evaluation uses its own project
and fresh tasks; neither this folder nor a working Lab 1 is needed to take it.

## 1. From source to execution

Lab 1's parser was a recognizer: it answered whether the token stream matched
the grammar. Here the recursive-descent parser returns an AST. A concrete parse
tree records punctuation and grammar productions; the AST keeps the structure
needed by later stages. Parentheses affect grouping, but there is no parenthesis
node. Assignment is a statement and never yields a value. A syntactically valid
program can still be ill-typed: `int x = true;` has an AST but cannot run.

| Stage | Input → output | What you implement |
|---|---|---|
| AST | Tokens → tree | Additive expressions and optional branches on `If` |
| Semantics | Tree → acceptance or first static diagnostic | Scope operations, conditions, calls, returns |
| Interpretation | Validated tree + streams → execution | Scoped assignment, logical evaluation, block control |

The provided lexer and AST use `minilang::Tok`, `SourceLocation`, and the
`AstSample1` node names, not Lab 1's `TokenId`. The parser uses the same MiniLang
syntax as Lab 1; see the EBNF in `src/Parser.hpp`. Integer literal magnitudes
above `2147483647` fail during parsing even after unary `-`; leading zeroes
are allowed. Blocks are required for `if`, `while` and `for` bodies. No code
generator is needed.

## 2. Build, run, and inspect

From the practice folder:

```sh
build=$(mktemp -d)
cmake -S . -B "$build"
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure
```

Rebuild after each change with `cmake --build "$build"`. Run only the group
in the table while working on that phase. The starter builds; tests that
reach a pending task fail with `TODO`, not with a MiniLang error.

| Try | What happens |
|---|---|
| `"$build/minilang" --ast examples/trace.min` | Parse and print an indented AST. No semantic analysis or execution. |
| `"$build/minilang" --check-only examples/trace.min` | Parse and analyze only; success prints nothing and never reads program input. |
| `"$build/minilang" examples/input.min < examples/input.stdin` | Parse, analyze, then execute; prints `42` followed by a newline once the tasks are finished. |

Diagnostics go to **stderr** as `file:line:column: ID: message`; columns and
lines start at 1. For diagnostics in your TODOs, use the specified ID and
position and write a short, nonempty message in English. AST/program output
goes to **stdout**. The driver stops after
the first diagnostic and does not execute a program that fails analysis.

| Exit | Meaning |
|---:|---|
| 0 | The requested stage finished successfully |
| 1 | Lexical/syntax diagnostic `P01` (Lab 1 used exit 2 for syntax errors) |
| 2 | Static semantic diagnostic (`S…`) |
| 3 | Runtime diagnostic (`R…`) |
| 4 | An unfinished starter task |
| 64 | Invalid CLI invocation or source file could not be opened |

## 3. Milestone A — Build AST nodes

Edit `src/ParserTasks.cpp`. A parser method consumes its production and
returns an owning pointer. The `std::unique_ptr` children own their subtrees;
use `std::move` when transferring ownership. `Node::kind()` identifies the
concrete node; `Visitor.hpp` shows the course's `Visitor<R>` alternative for
external operations. The supplied analyzer and interpreter use `kind()`
with a typed dispatch. The dump in `Ast.hpp` visits children in source order.

- **A1 — `Parser::additive`.** Complete `term (("+" | "-") term)*`. Preserve
  the order of operands, left association, and precedence (`term` handles
  `*` and `/`). In this lab, a binary node's location is the first token of
  that construct, not the operator's location. A literal uses its own token.
- **A2 — `Parser::ifStmt`.** Build `If` with its condition, then-block and
  optional `elseBranch`. A missing `else` is `nullptr`, not an empty block;
  `else if` is a nested `If` in the else branch. Save the `if` keyword's
  location. Missing mandatory syntax is a parser diagnostic.

```sh
ctest --test-dir "$build" -L ast --output-on-failure
```

Check that `x = (y + x) * 3;` has `*` at the top of its right-hand side,
with `+` on the left and `3` on the right. Contrast `8 - 3 - 1` with
`8 - (3 - 1)`. Inspect the position of the literal inside parentheses in
`tests/AstPositions.cpp`. Negative checks include missing operands, mandatory
braces, out-of-range literals, and chained assignment.

## 4. Milestone B — Analyze the tree

Edit `src/SemanticTasks.cpp`. A **type** describes what a value can be; the
symbol table holds types and function signatures, not values. `scopes_` has
the global scope first and the active scope last. The frame of a function
includes both its parameters and its body; only nested blocks introduce a new
scope. The `for` header opens a scope that includes the whole loop and ends
when the loop does. The supplied traversal handles declaration order, registers
a function's signature before its body so direct recursion works, and checks
operators, initializers, assignment and I/O. No forward declarations.

| TODO | Implement | Course rule IDs and location |
|---|---|---|
| B1 | `declare` / `lookup`: reject a duplicate in the current scope; otherwise permit shadowing and find the nearest declaration. `lookup` returns `nullptr` when absent. | S01 at the use (reported by caller); S02 or S19 at the declaration, according to the supplied `duplicate` argument |
| B2 | `condition`: infer the expression type and require `bool`. | S10 at the condition's first token |
| B3 | `call`: resolve the name, require a function, check arity, check argument types in argument order, and reject `void` in a value context. Return the result type. | S01, S12, S13, S15 at the callee; S14 at the mismatching argument |
| B4 | `checkReturn`: require an active function; accept a bare return only in a `void` function, or a value of the declared non-`void` type. | S18 outside a function; S17 for a missing value; S16 for an incompatible or forbidden value, all at `return` |

Only `int` and `bool` are value types. There are no implicit conversions;
`void` is only a function result type. Rule S20 (prove a non-`void` function
returns on all paths) is not part of this exercise. Run the semantic checks on
valid shadowing and recursion and on failures for unknown names, wrong types,
conditions, calls and returns.

```sh
ctest --test-dir "$build" -L semantic --output-on-failure
```

## 5. Milestone C — Execute the validated tree

Edit `src/InterpreterTasks.cpp`. Do not parse again or store runtime values in
the symbol table. The provided interpreter visits the same AST and stores
`Value` instances (`int32_t` or `bool`) in environments. Each call creates a
frame whose parent is **global**, never the caller. Arguments are evaluated
from left to right in the caller and passed by value. A function becomes
available at runtime when its top-level declaration is reached. Top-level
items execute in order. Nested blocks create child environments, as does the
`for` header; the body has its own child per iteration. The supplied loop
code propagates `Return` before running a `for` update.

| TODO | Implement | What to check |
|---|---|---|
| C1 | `Environment::assign`: update the nearest existing binding, without adding a variable. Missing bindings in a validated tree are an internal error. | The inner declaration changes; the shadowed outer one does not. Assignment can also reach a parent. |
| C2 | `Interpreter::logical`: left-to-right `&&` / `\|\|` with short-circuit. | The skipped operand is not evaluated, even if it would divide by zero. The needed operand is evaluated once. |
| C3 | `Interpreter::blockContents`: execute statements in the given environment until done or until a `Return`. Do not open another scope here. | Propagate `Flow::Return` unchanged (including a bare return with no value); do not execute later statements. `Flow::Normal` carries no value. |

Try the direct AST checks while B is incomplete. Complete C3 before the
scoped-assignment and nested-return fixtures; try the logic fixture on its own.
Then run all runtime checks and the full pipeline:

```sh
ctest --test-dir "$build" -R '^runtime_direct_' --output-on-failure
ctest --test-dir "$build" -L runtime --output-on-failure
ctest --test-dir "$build" -L end-to-end --output-on-failure
```

`print` writes one value per line, including `true` or `false`. Defaults for
uninitialized variables are `0` and `false`. `read` reads one decimal integer
from stdin. `R01` reports division by zero at the division node, `R02` reports
nonnumeric input at `read`, and `R03` reports excessive call depth at the call
site. The default limit is 128 active frames; you can pass `--max-depth N`
with `1 <= N <= 512`. The supplied implementation also fails safely if
arithmetic exceeds 32-bit range or execution hits a non-`void` fallthrough;
these cases are outside the exercise.

## 6. Worked trace: look at the same line in all three phases

Read `examples/trace.min`. In the inner block, `print units * 2;` has a `Print`
node with one `BinaryExpr` child (`Mul`), and that child has `IdentExpr` and
`IntLiteral` children. Syntax establishes grouping but does not decide which
`units` is meant. Static analysis sees the inner `units : int` in scope; the
multiplication's inferred type is `int`. Execution reads the inner value `7`
and writes `14` and a newline. The final `print units;` outside the block sees
the outer value `4`, so the complete output is `14\n4\n`.

## 7. Local finish checklist

- I can explain why AST construction succeeds for `int x = true;` while semantic analysis rejects it.
- I can predict which names are visible in the function body, a nested block, and after a `for` loop.
- I can trace a skipped operand and a `Return` that crosses a block and a loop.
- All four CTest groups pass; I compared the exact output and checked error positions.

The separate evaluation uses the same skills: inspect or build a small AST,
check a static rule, and execute part of a validated tree. The Workspace will
provide its own starter and instructions.
