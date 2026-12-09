#include "Lexer.hpp"

#include <unordered_map>

namespace minilang {

namespace {

bool isDigit(int c) { return c >= '0' && c <= '9'; }
bool isIdentStart(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
bool isIdentPart(int c) { return isIdentStart(c) || isDigit(c); }

// Keywords are not part of the DFA: they are recognised as identifiers and
// then looked up in this table (state 16).
Tok identKind(const std::string& text)
{
    static const std::unordered_map<std::string, Tok> keywords = {
        {"func", Tok::KwFunc}, {"int", Tok::KwInt},     {"bool", Tok::KwBool},     {"void", Tok::KwVoid},
        {"if", Tok::KwIf},     {"else", Tok::KwElse},   {"while", Tok::KwWhile},   {"for", Tok::KwFor},
        {"return", Tok::KwReturn}, {"print", Tok::KwPrint}, {"read", Tok::KwRead},
        {"true", Tok::KwTrue}, {"false", Tok::KwFalse},
    };
    auto it = keywords.find(text);
    return it == keywords.end() ? Tok::Ident : it->second;
}

} // namespace

// The state numbers are the nodes of the DFA in docs/MiniLang.gv, numbered in
// the order they appear in the file (0 is the start state). Accepting states
// are the double circles. A state that is accepting and has outgoing
// transitions implements "maximal munch": it takes the longer token when the
// next character allows it, otherwise it returns the token it already has.
Token Lexer::nextToken()
{
    std::string text;
    int state = 0;
    SourceLocation start{line, column};

    for (;;) {
        switch (state) {
        case 0:                                     // start
            start = {line, column};
            text.clear();

            if (ch == '\t' || ch == '\n' || ch == '\r' || ch == ' ') {
                nextChar();
                state = 1;
                break;
            }
            if (ch == EOF) {
                return {Tok::Eof, "<<EOF>>", start};
            }

            // Every other transition consumes the character and records it in the lexeme.
            {
                const int c = ch;
                text += static_cast<char>(c);
                nextChar();

                if (c == '!')                  state = 2;
                else if (c == '&')             state = 3;
                else if (c == '(')             state = 4;
                else if (c == ')')             state = 5;
                else if (c == '*')             state = 6;
                else if (c == '+')             state = 7;
                else if (c == ',')             state = 8;
                else if (c == '-')             state = 9;
                else if (c == '/')             state = 10;
                else if (isDigit(c))           state = 11;
                else if (c == ';')             state = 12;
                else if (c == '<')             state = 13;
                else if (c == '=')             state = 14;
                else if (c == '>')             state = 15;
                else if (isIdentStart(c))      state = 16;
                else if (c == '{')             state = 17;
                else if (c == '|')             state = 18;
                else if (c == '}')             state = 19;
                else                           return {Tok::Unknown, text, start};   // no transition
            }
            break;

        case 1:                                     // whitespace: accepted and ignored
            state = 0;
            break;

        case 2:                                     // "!"  (accepting) -> "!=" on '='
            if (ch == '=') { text += '='; nextChar(); state = 24; }
            else return {Tok::Bang, text, start};
            break;

        case 3:                                     // "&"  (not accepting) -> "&&" on '&'
            if (ch == '&') { text += '&'; nextChar(); state = 25; }
            else return {Tok::Unknown, text, start};   // a lone '&' is not a token
            break;

        case 4:  return {Tok::LParen, text, start};    // "("
        case 5:  return {Tok::RParen, text, start};    // ")"
        case 6:  return {Tok::Star, text, start};      // "*"
        case 7:  return {Tok::Plus, text, start};      // "+"
        case 8:  return {Tok::Comma, text, start};     // ","
        case 9:  return {Tok::Minus, text, start};     // "-"

        case 10:                                    // "/"  (accepting) -> "//" comment on '/'
            if (ch == '/') { nextChar(); state = 20; }
            else return {Tok::Slash, text, start};
            break;

        case 11:                                    // integer literal: [0-9]+
            if (isDigit(ch)) { text += static_cast<char>(ch); nextChar(); }
            else return {Tok::Number, text, start};
            break;

        case 12: return {Tok::Semi, text, start};      // ";"

        case 13:                                    // "<"  (accepting) -> "<=" on '='
            if (ch == '=') { text += '='; nextChar(); state = 21; }
            else return {Tok::Lt, text, start};
            break;

        case 14:                                    // "="  (accepting) -> "==" on '='
            if (ch == '=') { text += '='; nextChar(); state = 23; }
            else return {Tok::Assign, text, start};
            break;

        case 15:                                    // ">"  (accepting) -> ">=" on '='
            if (ch == '=') { text += '='; nextChar(); state = 22; }
            else return {Tok::Gt, text, start};
            break;

        case 16:                                    // identifier or keyword: [a-zA-Z_][a-zA-Z0-9_]*
            if (isIdentPart(ch)) { text += static_cast<char>(ch); nextChar(); }
            else return {identKind(text), text, start};
            break;

        case 17: return {Tok::LBrace, text, start};    // "{"

        case 18:                                    // "|"  (not accepting) -> "||" on '|'
            if (ch == '|') { text += '|'; nextChar(); state = 26; }
            else return {Tok::Unknown, text, start};   // a lone '|' is not a token
            break;

        case 19: return {Tok::RBrace, text, start};    // "}"

        case 20:                                    // line comment: "//" followed by anything but '\n'
            if (ch != '\n' && ch != EOF) nextChar();
            else state = 0;                            // accepted and ignored
            break;

        case 21: return {Tok::Le, text, start};        // "<="
        case 22: return {Tok::Ge, text, start};        // ">="
        case 23: return {Tok::EqEq, text, start};      // "=="
        case 24: return {Tok::Ne, text, start};        // "!="
        case 25: return {Tok::AndAnd, text, start};    // "&&"
        case 26: return {Tok::OrOr, text, start};      // "||"
        }
    }
}

const char* Lexer::tokenToString(Tok kind)
{
    switch (kind) {
    case Tok::Eof:      return "Eof";
    case Tok::Ident:    return "Ident";
    case Tok::Number:   return "Number";
    case Tok::KwFunc:   return "KwFunc";
    case Tok::KwInt:    return "KwInt";
    case Tok::KwBool:   return "KwBool";
    case Tok::KwVoid:   return "KwVoid";
    case Tok::KwIf:     return "KwIf";
    case Tok::KwElse:   return "KwElse";
    case Tok::KwWhile:  return "KwWhile";
    case Tok::KwFor:    return "KwFor";
    case Tok::KwReturn: return "KwReturn";
    case Tok::KwPrint:  return "KwPrint";
    case Tok::KwRead:   return "KwRead";
    case Tok::KwTrue:   return "KwTrue";
    case Tok::KwFalse:  return "KwFalse";
    case Tok::Plus:     return "Plus";
    case Tok::Minus:    return "Minus";
    case Tok::Star:     return "Star";
    case Tok::Slash:    return "Slash";
    case Tok::Lt:       return "Lt";
    case Tok::Le:       return "Le";
    case Tok::Gt:       return "Gt";
    case Tok::Ge:       return "Ge";
    case Tok::EqEq:     return "EqEq";
    case Tok::Ne:       return "Ne";
    case Tok::AndAnd:   return "AndAnd";
    case Tok::OrOr:     return "OrOr";
    case Tok::Bang:     return "Bang";
    case Tok::Assign:   return "Assign";
    case Tok::LParen:   return "LParen";
    case Tok::RParen:   return "RParen";
    case Tok::LBrace:   return "LBrace";
    case Tok::RBrace:   return "RBrace";
    case Tok::Comma:    return "Comma";
    case Tok::Semi:     return "Semi";
    case Tok::Unknown:  return "Unknown";
    }
    return "?";
}

} // namespace minilang
