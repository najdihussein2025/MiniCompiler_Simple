// Parser.cpp
// Recursive-descent parser for C++: one function per non-terminal of its grammar.
#include "Parser.h"

#include <set>

using namespace parsing;

namespace {

// The operators that bind more loosely than << in C++. After "cout << a" one of them means
// the programmer wanted "cout << (a < b)" but C++ would read "(cout << a) < b".
bool bindsLooserThanShift(const std::string& terminal)
{
    static const std::set<std::string> operators = {"<", ">", "<=", ">=", "==", "!=", "&&", "||"};
    return operators.count(terminal) > 0;
}

} // namespace

Parser::Parser(const std::vector<Token>& tokenList)
    : CFamilyParser(tokenList, Grammar::miniCpp())
{
}

std::string Parser::endOfProgramDescription() const
{
    return "the end of the program after the closing '}' of main";
}

std::string Parser::typeListForMessages() const
{
    return "int, float, double, char, bool or string";
}

// 'string' is std::string: it needs its header and the namespace like cout does.
void Parser::onTypeKeyword(const Token& token)
{
    if (token.lexeme == "string")
        checkStandardName(token);
}

// Remembers which headers the program includes. Any other directive (#define, #pragma, ...)
// is not part of C++: it is skipped with a warning, so a later use of a #define'd name
// does not come as a surprise.
void Parser::readDirective(const Token& directive)
{
    std::string text;
    for (char c : directive.lexeme) {
        if (c != ' ' && c != '\t')
            text += c;
    }
    if (text.compare(0, 8, "#include") != 0) {
        warning(directive, "Only #include directives are understood; '" + directive.lexeme +
                               "' is ignored");
        return;
    }
    if (text == "#include<iostream>")
        includesIostream = true;
    if (text == "#include<string>")
        includesString = true;
}

void Parser::checkStandardName(const Token& token)
{
    const std::string& name = token.lexeme;
    const bool hasHeader = name == "string" ? includesIostream || includesString : includesIostream;
    if ((hasHeader && usesNamespaceStd) || !warnedNames.insert(name).second)
        return;
    std::string missing;
    if (!hasHeader)
        missing = name == "string" ? "'#include <string>'" : "'#include <iostream>'";
    if (!usesNamespaceStd)
        missing += (missing.empty() ? "" : " and ") + std::string("'using namespace std;'");
    warning(token, "Standard C++ needs " + missing + " before '" + name +
                       "' can be used (C++ accepts it without)");
}

// Program → Header "int" "main" "(" ")" Block
Parser::AstPtr Parser::parseProgram(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Program");
    if (node == nullptr)
        return nullptr;
    parseHeader(*node);
    AstPtr program = makeNode(AstKind::Program, current());
    expect("int", *node, "'int main()' (a C++ program is one main function)");
    expect("main", *node, "'main' after 'int'");
    expect("(", *node, "'(' after 'main'");
    expect(")", *node, "')' after 'main('");
    adopt(*program, parseBlock(*node));
    return program;
}

// Header → DIRECTIVE Header | "using" "namespace" "std" ";" Header | ε
void Parser::parseHeader(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Header");
    if (node == nullptr)
        return;
    if (at("DIRECTIVE")) {
        readDirective(current());
        consume(*node);
        parseHeader(*node);
    } else if (at("using")) {
        consume(*node);
        expect("namespace", *node, "'namespace' after 'using'");
        expect("std", *node, "'std' after 'using namespace'");
        usesNamespaceStd = expect(";", *node, "';' after 'using namespace std'");
        parseHeader(*node);
    } else {
        addEpsilon(*node);
    }
}

// Stmt → Declaration | AssignStmt | IfStmt | WhileStmt | ForStmt
//      | OutputStmt | InputStmt | ReturnStmt | Block
// The FIRST sets of these nine choices are disjoint, so one token of lookahead decides.
Parser::AstPtr Parser::parseStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Stmt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Declaration"))
        return parseDeclaration(*node);
    if (startsWith("AssignStmt"))
        return parseAssignStmt(*node);
    if (startsWith("IfStmt"))
        return parseIfStmt(*node);
    if (startsWith("WhileStmt"))
        return parseWhileStmt(*node);
    if (startsWith("ForStmt"))
        return parseForStmt(*node);
    if (startsWith("OutputStmt"))
        return parseOutputStmt(*node);
    if (startsWith("InputStmt"))
        return parseInputStmt(*node);
    if (startsWith("ReturnStmt"))
        return parseReturnStmt(*node);
    if (startsWith("Block"))
        return parseBlock(*node);
    syntaxError("a statement");
    return nullptr;
}

// Input, output and return.

// OutputStmt → "cout" OutItem OutRest ";"
Parser::AstPtr Parser::parseOutputStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "OutputStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr print = makeNode(AstKind::Print, current());
    checkStandardName(current());
    expect("cout", *node, "'cout'");
    parseOutItem(*node, *print);
    parseOutRest(*node, *print);
    if (bindsLooserThanShift(currentTerminal())) {
        syntaxError("';' or '<<' in the cout statement", false,
                    "'<<' binds more tightly than '" + current().lexeme +
                        "' in C++, so put that expression in parentheses");
    }
    expect(";", *node, "';' at the end of the cout statement");
    return print;
}

// OutItem → "<<" OutValue
void Parser::parseOutItem(ParseTreeNode& parent, AstNode& print)
{
    ParseTreeNode* node = openRule(parent, "OutItem");
    if (node == nullptr)
        return;
    expect("<<", *node, "'<<' after 'cout'");
    adopt(print, parseOutValue(*node));
}

// OutValue → "endl" | AddExpr
// Not a full Expr: in C++ "cout << a < b" means "(cout << a) < b", because << binds more
// tightly than comparisons and logical operators. Only arithmetic can follow "<<" without
// parentheses.
Parser::AstPtr Parser::parseOutValue(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "OutValue");
    if (node == nullptr)
        return nullptr;
    if (at("endl")) {
        AstPtr endLine = makeNode(AstKind::Endl, current());
        checkStandardName(current());
        consume(*node);
        return endLine;
    }
    return parseAddExpr(*node);
}

// OutRest → OutItem OutRest | ε
void Parser::parseOutRest(ParseTreeNode& parent, AstNode& print)
{
    ParseTreeNode* node = openRule(parent, "OutRest");
    if (node == nullptr)
        return;
    if (startsWith("OutItem")) {
        parseOutItem(*node, print);
        parseOutRest(*node, print);
    } else {
        addEpsilon(*node);
    }
}

// InputStmt → "cin" ">>" IDENTIFIER InRest ";"
Parser::AstPtr Parser::parseInputStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "InputStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr read = makeNode(AstKind::Read, current());
    checkStandardName(current());
    expect("cin", *node, "'cin'");
    expect(">>", *node, "'>>' after 'cin'");
    AstPtr target = variableNode(current());
    if (expect("IDENTIFIER", *node, "a variable name after '>>'"))
        adopt(*read, std::move(target));
    parseInRest(*node, *read);
    expect(";", *node, "';' at the end of the cin statement");
    return read;
}

// InRest → ">>" IDENTIFIER InRest | ε
void Parser::parseInRest(ParseTreeNode& parent, AstNode& read)
{
    ParseTreeNode* node = openRule(parent, "InRest");
    if (node == nullptr)
        return;
    if (!at(">>")) {
        addEpsilon(*node);
        return;
    }
    consume(*node);
    AstPtr target = variableNode(current());
    if (expect("IDENTIFIER", *node, "a variable name after '>>'"))
        adopt(read, std::move(target));
    parseInRest(*node, read);
}

// ReturnStmt → "return" Expr ";"
Parser::AstPtr Parser::parseReturnStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ReturnStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr returnNode = makeNode(AstKind::Return, current());
    expect("return", *node, "'return'");
    adopt(*returnNode, parseExpr(*node));
    expect(";", *node, "';' after the return value");
    return returnNode;
}

// Primary → INT_LITERAL | FLOAT_LITERAL | STRING_LITERAL | CHAR_LITERAL | "true" | "false"
//         | IDENTIFIER | "(" Expr ")"
// Parentheses only steer the shape of the tree, so they leave no node in the AST.
Parser::AstPtr Parser::parsePrimary(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Primary");
    if (node == nullptr)
        return nullptr;
    const Token& token = current();
    if (at("(")) {
        consume(*node);
        AstPtr inner = parseExpr(*node);
        expect(")", *node, "')' to close the '(' on line " + std::to_string(token.line));
        return inner;
    }
    if (at("IDENTIFIER")) {
        AstPtr variable = variableNode(token);
        consume(*node);
        return variable;
    }
    if (startsWith("Primary")) {
        // Every remaining choice is a literal.
        AstPtr literal = literalNode(token);
        consume(*node);
        return literal;
    }
    syntaxError("an expression");
    return nullptr;
}
