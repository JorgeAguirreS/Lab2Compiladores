#pragma once
#include "SourceLocation.hpp"
#include <stdexcept>
#include <string>
#include <utility>

namespace minilang {
struct Diagnostic : std::runtime_error {
    int status;
    SourceLocation loc;
    std::string id;
    Diagnostic(int status, SourceLocation loc, std::string id, const std::string& message)
        : std::runtime_error(message), status(status), loc(loc), id(std::move(id)) {}
};
[[noreturn]] inline void unfinished(SourceLocation loc, const char* task) {
    throw Diagnostic(4, loc, "TODO", task);
}
[[noreturn]] inline void semanticError(SourceLocation loc, const char* rule, const char* message) {
    throw Diagnostic(2, loc, rule, message);
}
[[noreturn]] inline void runtimeError(SourceLocation loc, const char* rule, const char* message) {
    throw Diagnostic(3, loc, rule, message);
}
} // namespace minilang
