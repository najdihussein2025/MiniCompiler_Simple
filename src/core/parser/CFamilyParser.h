// CFamilyParser.h
// The grammar rules that C++, Java and C# write the same way: blocks in braces,
// declarations "Type name = value;", assignments, if / else, while, for, and the whole
// expression grammar (|| && == < + * unary). Each of the three parsers derives from this class
// and adds its own program structure, statements (output, input, exit) and primary
// expressions. The rule names are the same in the three grammars, so the parse trees look
// alike, which makes the languages easy to compare in the GUI.
#pragma once

#include "ParserBase.h"

#include <string>
#include <vector>

class CFamilyParser : public ParserBase {
protected:
    CFamilyParser(const std::vector<Token>& tokens, const Grammar& grammar);

    using SubParser = AstPtr (CFamilyParser::*)(ParseTreeNode&);

    // Statements. parseStmt is language-specific: each language has its own list of statements.
    AstPtr parseBlock(ParseTreeNode& parent);
    void parseStmtList(ParseTreeNode& parent, AstNode& block);
    virtual AstPtr parseStmt(ParseTreeNode& parent) = 0;
    AstPtr parseDeclaration(ParseTreeNode& parent);
    std::string parseType(ParseTreeNode& parent);
    AstPtr parseInitOpt(ParseTreeNode& parent);
    AstPtr parseAssignStmt(ParseTreeNode& parent);
    AstPtr parseAssignment(ParseTreeNode& parent);
    void parseAssignTail(ParseTreeNode& parent, AstNode& assign);
    AstPtr parseIfStmt(ParseTreeNode& parent);
    AstPtr parseElsePart(ParseTreeNode& parent);
    AstPtr parseWhileStmt(ParseTreeNode& parent);
    AstPtr parseForStmt(ParseTreeNode& parent);
    AstPtr parseForInit(ParseTreeNode& parent);

    // Expressions, one level per precedence. parsePrimary is language-specific.
    AstPtr parseExpr(ParseTreeNode& parent);
    AstPtr parseOrExpr(ParseTreeNode& parent);
    AstPtr parseOrTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseAndExpr(ParseTreeNode& parent);
    AstPtr parseAndTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseEqExpr(ParseTreeNode& parent);
    AstPtr parseEqTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseRelExpr(ParseTreeNode& parent);
    AstPtr parseRelTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseAddExpr(ParseTreeNode& parent);
    AstPtr parseAddTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseMulExpr(ParseTreeNode& parent);
    AstPtr parseMulTail(ParseTreeNode& parent, AstPtr left);
    AstPtr parseUnary(ParseTreeNode& parent);
    virtual AstPtr parsePrimary(ParseTreeNode& parent) = 0;

    // The five expression tails share one shape:  Tail → op Operand Tail | ε
    AstPtr parseOperatorTail(ParseTreeNode& parent, const std::string& tailName,
                             const std::vector<std::string>& operators, SubParser parseOperand,
                             AstPtr left);

    // A Literal node for the current token (INT_LITERAL, FLOAT_LITERAL, ..., true, false).
    AstPtr literalNode(const Token& token);

    // Language hooks.
    // The shared type name ("bool", "string") of a type keyword ("boolean", "String", ...).
    virtual std::string sharedTypeName(const std::string& keyword) const { return keyword; }
    // "int, float, double, char, bool or string": the types listed in error messages.
    virtual std::string typeListForMessages() const = 0;
    // Called when a type keyword is read (C++ checks that 'string' has its #include).
    virtual void onTypeKeyword(const Token&) {}
};
