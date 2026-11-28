// PythonIndentation.cpp
// Adds Python's NEWLINE, INDENT and DEDENT tokens after the DFA, from the indentation
// of each line.
#include "PythonIndentation.h"

namespace {

// The text of line `lineNumber` (1-based), without its line break.
std::string sourceLine(const std::string& source, int lineNumber)
{
    std::size_t start = 0;
    for (int line = 1; line < lineNumber; ++line) {
        start = source.find('\n', start);
        if (start == std::string::npos)
            return "";
        ++start;
    }
    std::size_t end = source.find('\n', start);
    if (end == std::string::npos)
        end = source.size();
    return source.substr(start, end - start);
}

Token layoutToken(TokenType type, int line, int column)
{
    Token token;
    token.type = type;
    token.line = line;
    token.column = column;
    return token;
}

int endColumn(const Token& token)
{
    int count = 0;
    for (char c : token.lexeme) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80)
            ++count;
    }
    return token.column + count;
}

} // namespace

std::vector<Token> addPythonLayoutTokens(const std::vector<Token>& tokens, const std::string& source,
                                         std::vector<Diagnostic>& diagnostics)
{
    std::vector<Token> result;
    std::vector<int> indentStack = {1};   // columns of the open blocks; column 1 = top level
    int parenthesisDepth = 0;
    int lastLine = 0;

    for (const Token& token : tokens) {
        if (token.type == TokenType::EndOfInput)
            break;

        const bool startsLine = token.line != lastLine;
        if (startsLine && parenthesisDepth == 0) {
            // The previous logical line is complete.
            if (!result.empty() && result.back().type != TokenType::Newline) {
                const Token& last = result.back();
                result.push_back(layoutToken(TokenType::Newline, last.line, endColumn(last)));
            }

            // Python counts a tab as "up to the next multiple of 8", which makes mixed tabs
            // and spaces confusing; Python simply asks for spaces.
            const std::string margin = sourceLine(source, token.line).substr(
                0, static_cast<std::size_t>(token.column > 1 ? token.column - 1 : 0));
            if (margin.find('\t') != std::string::npos) {
                diagnostics.push_back({Stage::Lexical, Severity::Error, token.line, 1,
                                       "Indent with spaces, not tabs (Python does not accept "
                                       "tabs in indentation)"});
            }

            const int column = token.column;
            if (column > indentStack.back()) {
                indentStack.push_back(column);
                result.push_back(layoutToken(TokenType::Indent, token.line, 1));
            } else {
                while (column < indentStack.back()) {
                    indentStack.pop_back();
                    result.push_back(layoutToken(TokenType::Dedent, token.line, 1));
                }
                if (column != indentStack.back()) {
                    diagnostics.push_back({Stage::Lexical, Severity::Error, token.line, column,
                                           "This line's indentation does not match any outer "
                                           "block (unindent to column " +
                                               std::to_string(indentStack.back()) + ")"});
                }
            }
        }
        lastLine = token.line;

        if (token.type == TokenType::Separator && token.lexeme == "(")
            ++parenthesisDepth;
        if (token.type == TokenType::Separator && token.lexeme == ")" && parenthesisDepth > 0)
            --parenthesisDepth;
        result.push_back(token);
    }

    // End of file: close the last line and every block that is still open.
    if (!result.empty() && result.back().type != TokenType::Newline) {
        const Token& last = result.back();
        result.push_back(layoutToken(TokenType::Newline, last.line, endColumn(last)));
    }
    const Token end = tokens.empty() ? layoutToken(TokenType::EndOfInput, 1, 1) : tokens.back();
    while (indentStack.size() > 1) {
        indentStack.pop_back();
        result.push_back(layoutToken(TokenType::Dedent, end.line, end.column));
    }
    result.push_back(layoutToken(TokenType::EndOfInput, end.line, end.column));
    return result;
}
