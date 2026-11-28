// PythonParser.h
// Syntax analysis of Python by recursive descent, one function per non-terminal of
// Grammar::forLanguage(Language::Python). Blocks are delimited by the INDENT and DEDENT tokens
// of the indentation pass, so the grammar needs no braces and has no dangling else.
//
// Python constructs are written in the shared AST like this:
//   x += e                     Assign x = (x + e), with Python's operators: /= is real division
//                              ("real/"), //= rounds down ("floor/"), %= too ("floor%")
//   print(a, b, sep=s, end=e)  Print [a, s, b, e]   (default sep " ", default end a newline)
//   for i in range(a, b, s)    ForRange i [a, b, s, body]
//   a < b < c                  a < b and b < c       (b is not read twice: no side effects)
//   input(p), int(x), str(x)   InputLine [p], Cast int [x], Cast string [x]
//   exit(n), sys.exit(n)       Return [n]
// Variables have no declarations: semantic analysis turns each first assignment into one.
#pragma once

#include "ParserBase.h"

#include <string>
#include <vector>

class PythonParser : public ParserBase {
public:
    explicit PythonParser(const std::vector<Token>& tokens);

protected:
    AstPtr parseStartSymbol(ParseTreeNode& holder) override { return parseProgram(holder); }
    std::string endOfProgramDescription() const override { return "the end of the program"; }
    bool reportedAfterPrevious(const std::string& terminal) const override;

private:
    using SubParser = AstPtr (PythonParser::*)(ParseTreeNode&);

    AstPtr parseProgram(ParseTreeNode& parent);
    void parseStmtList(ParseTreeNode& parent, AstNode& block);
    AstPtr parseStmt(ParseTreeNode& parent);
    AstPtr parseSimpleStmt(ParseTreeNode& parent);
    AstPtr parseIdentTail(ParseTreeNode& parent, const Token& name);
    std::string parseAssignOp(ParseTreeNode& parent);
    AstPtr parsePrintStmt(ParseTreeNode& parent);
    void parsePrintArgs(ParseTreeNode& parent, AstNode& print);
    AstPtr parseArgOpt(ParseTreeNode& parent);
    AstPtr parseIfStmt(ParseTreeNode& parent);
    AstPtr parseElsePart(ParseTreeNode& parent);
    AstPtr parseWhileStmt(ParseTreeNode& parent);
    AstPtr parseForStmt(ParseTreeNode& parent);
    AstPtr parseSuite(ParseTreeNode& parent);

    AstPtr parseExpr(ParseTreeNode& parent);
    AstPtr parseOrTest(ParseTreeNode& parent);
    AstPtr parseAndTest(ParseTreeNode& parent);
    AstPtr parseNotTest(ParseTreeNode& parent);
    AstPtr parseComparison(ParseTreeNode& parent);
    AstPtr parseArithExpr(ParseTreeNode& parent);
    AstPtr parseTerm(ParseTreeNode& parent);
    AstPtr parseFactor(ParseTreeNode& parent);
    AstPtr parseAtom(ParseTreeNode& parent);

    // Tail → op Operand Tail | ε, with the AST built to the left (a - b - c is (a - b) - c).
    // `astOperators` gives the AST operator for each grammar operator ("and" → "&&", ...).
    AstPtr parseOperatorTail(ParseTreeNode& parent, const std::string& tailName,
                             const std::vector<std::string>& operators,
                             const std::vector<std::string>& astOperators, SubParser parseOperand,
                             AstPtr left);
    AstPtr parseCompTail(ParseTreeNode& parent, AstPtr left, AstPtr previousRight);

    bool importsSys = false;
};
