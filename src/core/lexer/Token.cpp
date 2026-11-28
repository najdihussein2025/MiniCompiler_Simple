// Token.cpp
// Names of the token classes.
#include "Token.h"

std::string tokenTypeToString(TokenType type)
{
    switch (type) {
    case TokenType::Keyword:       return "Keyword";
    case TokenType::Identifier:    return "Identifier";
    case TokenType::IntLiteral:    return "IntLiteral";
    case TokenType::FloatLiteral:  return "FloatLiteral";
    case TokenType::StringLiteral: return "StringLiteral";
    case TokenType::CharLiteral:   return "CharLiteral";
    case TokenType::Operator:      return "Operator";
    case TokenType::Separator:     return "Separator";
    case TokenType::Directive:     return "Directive";
    case TokenType::Newline:       return "Newline";
    case TokenType::Indent:        return "Indent";
    case TokenType::Dedent:        return "Dedent";
    case TokenType::EndOfInput:    return "EndOfInput";
    case TokenType::Error:         return "Error";
    }
    return "?";
}
