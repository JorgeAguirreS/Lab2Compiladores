#pragma once

#include <istream>
#include <string>
#include "SourceLocation.hpp"

namespace minilang {

enum class Tok {
    Eof, Ident, Number,
    // keywords
    KwFunc, KwInt, KwBool, KwVoid, KwIf, KwElse, KwWhile, KwFor, KwReturn, KwPrint, KwRead, KwTrue, KwFalse,
    // operators
    Plus, Minus, Star, Slash, Lt, Le, Gt, Ge, EqEq, Ne, AndAnd, OrOr, Bang, Assign,
    // punctuation
    LParen, RParen, LBrace, RBrace, Comma, Semi,
    Unknown,
};

struct Token {
    Tok kind = Tok::Eof;
    std::string text;
    SourceLocation loc;
};

// Hand-written scanner. Its states follow the DFA that reflex builds from
// MiniLang.l (docs/MiniLang.gv / MiniLang.svg), see Lexer.cpp.
class Lexer {
public:
    explicit Lexer(std::istream& in) : input(in) { nextChar(); }

    // Returns the next token; at the end of the input it returns Tok::Eof forever.
    Token nextToken();

    static const char* tokenToString(Tok kind);

private:
    // Reads the next character and keeps track of its line/column.
    void nextChar()
    {
        if (ch == '\n') {
            ++line;
            column = 0;
        }
        ch = input.get();
        ++column;
    }

private:
    std::istream& input;
    int ch = '\0';
    int line = 1;
    int column = 0;
};

} // namespace minilang
