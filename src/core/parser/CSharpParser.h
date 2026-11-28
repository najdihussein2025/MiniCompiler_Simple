// CSharpParser.h
// Syntax analysis of C# by recursive descent, one function per non-terminal of
// Grammar::forLanguage(Language::CSharp). The statements and expressions C# shares with
// C++ and Java come from CFamilyParser; this class adds "using System;", the class
// with its static Main, Console.Write / WriteLine / ReadLine, Environment.Exit, return with an
// exit code (int Main), casts and conversions (int.Parse, Convert.ToInt32, x.ToString()).
#pragma once

#include "CFamilyParser.h"

#include <string>
#include <vector>

class CSharpParser : public CFamilyParser {
public:
    explicit CSharpParser(const std::vector<Token>& tokens);

protected:
    AstPtr parseStartSymbol(ParseTreeNode& holder) override { return parseProgram(holder); }
    std::string endOfProgramDescription() const override;
    AstPtr parseStmt(ParseTreeNode& parent) override;
    AstPtr parsePrimary(ParseTreeNode& parent) override;
    std::string typeListForMessages() const override;

private:
    AstPtr parseProgram(ParseTreeNode& parent);
    void parseUsingList(ParseTreeNode& parent);
    void parseClassModifiers(ParseTreeNode& parent);
    AstPtr parseMainMethod(ParseTreeNode& parent);
    void parseMainAccess(ParseTreeNode& parent);
    void parseMainType(ParseTreeNode& parent);
    void parseMainParams(ParseTreeNode& parent);
    AstPtr parseConsoleStmt(ParseTreeNode& parent);
    AstPtr parseExitStmt(ParseTreeNode& parent);
    AstPtr parseArgOpt(ParseTreeNode& parent);
    AstPtr parseReturnStmt(ParseTreeNode& parent);
    AstPtr parseMemberOpt(ParseTreeNode& parent, const Token& receiver);
    AstPtr parseParenRest(ParseTreeNode& parent, const Token& open);
    std::string parseTypeKeyword(ParseTreeNode& parent, const std::string& rule);

    bool mainReturnsInt = false;
    bool usesSystem = false;
};
