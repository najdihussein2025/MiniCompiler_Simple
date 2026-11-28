// Token.h
// The output of lexical analysis: the source text cut into classified pieces.
#pragma once

#include <string>

enum class TokenType {
    Keyword,
    Identifier,
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    CharLiteral,
    Operator,
    Separator,
    Directive,
    Newline,     // Python only: the end of a logical line (added by the indentation pass)
    Indent,      // Python only: the next line is indented deeper (a block starts)
    Dedent,      // Python only: the indentation goes back (a block ends)
    EndOfInput,
    Error
};

struct Token {
    TokenType type = TokenType::Error;
    std::string lexeme;     // exact text from the source (string/char literals keep their quotes)
    int line = 1;           // 1-based
    int column = 1;         // 1-based, position of the first character
};

std::string tokenTypeToString(TokenType type);   // "Keyword", "Identifier", ...
