// JavaParser.h
// Syntax analysis of Java by recursive descent, one function per non-terminal of
// Grammar::forLanguage(Language::Java). The statements and expressions Java shares with
// C++ come from CFamilyParser; this class adds the class and main method around them,
// System.out.println / System.exit, the Scanner for input, casts and library calls
// (Integer.parseInt, String.valueOf, s.equals(t), sc.nextInt(), ...).
#pragma once

#include "CFamilyParser.h"

#include <set>
#include <string>
#include <vector>

class JavaParser : public CFamilyParser {
public:
    explicit JavaParser(const std::vector<Token>& tokens);

protected:
    AstPtr parseStartSymbol(ParseTreeNode& holder) override { return parseProgram(holder); }
    std::string endOfProgramDescription() const override;
    AstPtr parseStmt(ParseTreeNode& parent) override;
    AstPtr parsePrimary(ParseTreeNode& parent) override;
    std::string sharedTypeName(const std::string& keyword) const override;
    std::string typeListForMessages() const override;

private:
    AstPtr parseProgram(ParseTreeNode& parent);
    void parseImportList(ParseTreeNode& parent);
    void parseNameRest(ParseTreeNode& parent, std::string& name);
    AstPtr parseMainMethod(ParseTreeNode& parent);
    void parseScannerDecl(ParseTreeNode& parent);
    AstPtr parseSystemStmt(ParseTreeNode& parent);
    AstPtr parseArgOpt(ParseTreeNode& parent);
    AstPtr parseReturnStmt(ParseTreeNode& parent);
    AstPtr parseMemberOpt(ParseTreeNode& parent, const Token& receiver);
    std::string parseLibraryClass(ParseTreeNode& parent);
    AstPtr parseParenRest(ParseTreeNode& parent, const Token& open);
    std::string parseCastType(ParseTreeNode& parent);

    bool importsScanner = false;
    std::set<std::string> scanners;   // names of the Scanner variables declared so far
};
