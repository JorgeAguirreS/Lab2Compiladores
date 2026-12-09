#pragma once

namespace minilang {

// Position of the first token of a construct (1-based). It is stored in every
// token and every AST node, and it is what the error messages report.
struct SourceLocation {
    int line = 1;
    int column = 1;
};

} // namespace minilang
