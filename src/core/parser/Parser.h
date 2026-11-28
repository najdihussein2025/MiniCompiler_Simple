// Parser.h
// Syntax analysis of C++ (brief 4.3) by recursive descent: one function per non-terminal
// of the C++ grammar (Grammar::miniCpp()). It checks the token sequence and builds the
// parse tree and the AST in a single pass. It stops at the first syntax error.
//
// The rules C++ shares with Java and C# (blocks, declarations, if, while, for and
// all expressions) are in CFamilyParser; this class adds the program structure (#include,
// using namespace std, int main()), cout, cin, return and the C++ primary expressions.
#pragma once

#include "CFamilyParser.h"

#include <set>
#include <string>
#include <vector>

class Parser : public CFamilyParser {
public:
    explicit Parser(const std::vector<Token>& tokens);

protected:
    AstPtr parseStartSymbol(ParseTreeNode& holder) override { return parseProgram(holder); }
    std::string endOfProgramDescription() const override;
    AstPtr parseStmt(ParseTreeNode& parent) override;
    AstPtr parsePrimary(ParseTreeNode& parent) override;
    std::string typeListForMessages() const override;
    void onTypeKeyword(const Token& token) override;

private:
    AstPtr parseProgram(ParseTreeNode& parent);
    void parseHeader(ParseTreeNode& parent);
    AstPtr parseOutputStmt(ParseTreeNode& parent);
    void parseOutItem(ParseTreeNode& parent, AstNode& print);
    AstPtr parseOutValue(ParseTreeNode& parent);
    void parseOutRest(ParseTreeNode& parent, AstNode& print);
    AstPtr parseInputStmt(ParseTreeNode& parent);
    void parseInRest(ParseTreeNode& parent, AstNode& read);
    AstPtr parseReturnStmt(ParseTreeNode& parent);

    // Standard C++ needs the right #include and "using namespace std;" for cout, cin, endl and
    // string. C++ accepts them anyway, but warns, so the program stays valid C++.
    void readDirective(const Token& directive);
    void checkStandardName(const Token& token);

    bool includesIostream = false;
    bool includesString = false;
    bool usesNamespaceStd = false;
    std::set<std::string> warnedNames;   // standard names already warned about
};
