// CSharpParser.cpp
// Recursive-descent parser for C#: one function per non-terminal of its grammar.
#include "CSharpParser.h"

using namespace parsing;

CSharpParser::CSharpParser(const std::vector<Token>& tokens)
    : CFamilyParser(tokens, Grammar::forLanguage(Language::CSharp))
{
}

std::string CSharpParser::endOfProgramDescription() const
{
    return "the end of the program after the closing '}' of the class";
}

std::string CSharpParser::typeListForMessages() const
{
    return "int, double, float, char, bool or string";
}

// Program → UsingList ClassModifiers "class" IDENTIFIER "{" MainMethod "}"
CSharpParser::AstPtr CSharpParser::parseProgram(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Program");
    if (node == nullptr)
        return nullptr;
    parseUsingList(*node);
    parseClassModifiers(*node);
    AstPtr program = makeNode(AstKind::Program, current());
    expect("class", *node, "'class' (a C# program is one class with a Main method)");
    expect("IDENTIFIER", *node, "the name of the class");
    expect("{", *node, "'{' to open the class");
    adopt(*program, parseMainMethod(*node));
    expect("}", *node, "'}' to close the class (C# classes contain only Main)");
    return program;
}

// UsingList → "using" IDENTIFIER ";" UsingList | ε
void CSharpParser::parseUsingList(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "UsingList");
    if (node == nullptr)
        return;
    if (!at("using")) {
        addEpsilon(*node);
        return;
    }
    const Token start = current();
    consume(*node);
    const std::string name = current().lexeme;
    expect("IDENTIFIER", *node, "a namespace after 'using' (System)");
    if (name == "System")
        usesSystem = true;
    else if (!hasFailed())
        warning(start, "Only the System namespace is used by C#; 'using " + name + "' is ignored");
    expect(";", *node, "';' after 'using " + name + "'");
    parseUsingList(*node);
}

// ClassModifiers → "public" ClassModifiers | "static" ClassModifiers | ε
void CSharpParser::parseClassModifiers(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ClassModifiers");
    if (node == nullptr)
        return;
    if (at("public") || at("static")) {
        consume(*node);
        parseClassModifiers(*node);
    } else {
        addEpsilon(*node);
    }
}

// MainMethod → MainAccess "static" MainType IDENTIFIER "(" MainParams ")" Block
CSharpParser::AstPtr CSharpParser::parseMainMethod(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MainMethod");
    if (node == nullptr)
        return nullptr;
    parseMainAccess(*node);
    expect("static", *node, "'static void Main()' (Main must be static)");
    parseMainType(*node);
    if (at("IDENTIFIER") && current().lexeme != "Main")
        reportError("The method of a C# program must be called 'Main', not '" +
                        current().lexeme + "'", false);
    expect("IDENTIFIER", *node, "'Main'");
    expect("(", *node, "'(' after 'Main'");
    parseMainParams(*node);
    expect(")", *node, "')' after the parameters of Main");
    if (!hasFailed() && !usesSystem)
        warning(previous(), "C# needs 'using System;' for Console and Environment (C# accepts it without)");
    return parseBlock(*node);
}

// MainAccess → "public" | ε
void CSharpParser::parseMainAccess(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MainAccess");
    if (node == nullptr)
        return;
    if (at("public"))
        consume(*node);
    else
        addEpsilon(*node);
}

// MainType → "void" | "int"
void CSharpParser::parseMainType(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MainType");
    if (node == nullptr)
        return;
    if (at("void") || at("int")) {
        mainReturnsInt = at("int");
        consume(*node);
    } else {
        syntaxError("'void' or 'int' (the return type of Main)");
    }
}

// MainParams → "string" "[" "]" IDENTIFIER | ε
void CSharpParser::parseMainParams(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MainParams");
    if (node == nullptr)
        return;
    if (!at("string")) {
        addEpsilon(*node);
        return;
    }
    consume(*node);
    expect("[", *node, "'[' in 'string[] args'");
    expect("]", *node, "']' in 'string[] args'");
    expect("IDENTIFIER", *node, "a parameter name (args)");
}

// Stmt → Declaration | AssignStmt | IfStmt | WhileStmt | ForStmt | ConsoleStmt | ExitStmt
//      | ReturnStmt | Block
CSharpParser::AstPtr CSharpParser::parseStmt(ParseTreeNode& parent)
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
    if (startsWith("ConsoleStmt"))
        return parseConsoleStmt(*node);
    if (startsWith("ExitStmt"))
        return parseExitStmt(*node);
    if (startsWith("ReturnStmt"))
        return parseReturnStmt(*node);
    if (startsWith("Block"))
        return parseBlock(*node);
    syntaxError("a statement");
    return nullptr;
}

// ConsoleStmt → "Console" "." IDENTIFIER "(" ArgOpt ")" ";"      Console.Write / WriteLine
CSharpParser::AstPtr CSharpParser::parseConsoleStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ConsoleStmt");
    if (node == nullptr)
        return nullptr;
    const Token start = current();
    expect("Console", *node, "'Console'");
    expect(".", *node, "'.' after 'Console'");
    const Token method = current();
    expect("IDENTIFIER", *node, "'WriteLine' or 'Write' after 'Console.'");
    if (!hasFailed() && method.lexeme != "WriteLine" && method.lexeme != "Write") {
        reportError("A C# statement uses Console.WriteLine or Console.Write, not Console." +
                        method.lexeme + (method.lexeme == "ReadLine" ? " (its value must be stored: "
                                                                       "string s = Console.ReadLine();)"
                                                                     : ""),
                    false);
        return nullptr;
    }
    AstPtr print = makeNode(AstKind::Print, start);
    expect("(", *node, "'(' after '" + method.lexeme + "'");
    AstPtr value = parseArgOpt(*node);
    if (!value && method.lexeme == "Write" && !hasFailed()) {
        syntaxError("a value to print (Console.Write needs one)");
        return nullptr;
    }
    adopt(*print, std::move(value));
    if (method.lexeme == "WriteLine")
        print->children.push_back(makeNode(AstKind::Endl, method));
    expect(")", *node, "')' to close '" + method.lexeme + "('");
    expect(";", *node, "';' at the end of the statement");
    return print;
}

// ExitStmt → "Environment" "." IDENTIFIER "(" Expr ")" ";"       Environment.Exit(code)
CSharpParser::AstPtr CSharpParser::parseExitStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ExitStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr exit = makeNode(AstKind::Return, current());
    expect("Environment", *node, "'Environment'");
    expect(".", *node, "'.' after 'Environment'");
    const Token method = current();
    expect("IDENTIFIER", *node, "'Exit' after 'Environment.'");
    if (!hasFailed() && method.lexeme != "Exit") {
        reportError("C# knows Environment.Exit(code), not Environment." + method.lexeme, false);
        return nullptr;
    }
    expect("(", *node, "'(' after 'Exit'");
    adopt(*exit, parseExpr(*node));
    expect(")", *node, "')' after the exit code");
    expect(";", *node, "';' after 'Environment.Exit(...)'");
    return exit;
}

// ArgOpt → Expr | ε
CSharpParser::AstPtr CSharpParser::parseArgOpt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ArgOpt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Expr"))
        return parseExpr(*node);
    addEpsilon(*node);
    return nullptr;
}

// ReturnStmt → "return" ReturnValue ";"        ReturnValue → Expr | ε
// "return;" in void Main, "return code;" in int Main (the code is the program's exit code).
CSharpParser::AstPtr CSharpParser::parseReturnStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ReturnStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr returnNode = makeNode(AstKind::Return, current());
    expect("return", *node, "'return'");
    ParseTreeNode* value = openRule(*node, "ReturnValue");
    if (value == nullptr)
        return nullptr;
    if (startsWith("Expr")) {
        if (!mainReturnsInt) {
            reportError("'void Main' cannot return a value (write 'static int Main()' or use "
                        "Environment.Exit(code))", false);
            return nullptr;
        }
        adopt(*returnNode, parseExpr(*value));
    } else {
        addEpsilon(*value);
        if (mainReturnsInt && !hasFailed()) {
            syntaxError("the exit code after 'return' ('int Main' must return a value)");
            return nullptr;
        }
    }
    expect(";", *node, "';' after the return statement");
    return returnNode;
}

// Primary → INT_LITERAL | FLOAT_LITERAL | STRING_LITERAL | CHAR_LITERAL | "true" | "false"
//         | IDENTIFIER MemberOpt | NumberType "." IDENTIFIER "(" Expr ")"
//         | "Convert" "." IDENTIFIER "(" Expr ")" | "Console" "." IDENTIFIER "(" ")"
//         | "(" ParenRest
CSharpParser::AstPtr CSharpParser::parsePrimary(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Primary");
    if (node == nullptr)
        return nullptr;
    const Token token = current();
    if (at("(")) {
        consume(*node);
        return parseParenRest(*node, token);
    }
    if (at("IDENTIFIER")) {
        consume(*node);
        return parseMemberOpt(*node, token);
    }
    if (startsWith("NumberType") || at("Convert")) {
        // int.Parse(s), double.Parse(s), float.Parse(s), Convert.ToInt32(s), Convert.ToDouble(s),
        // Convert.ToString(x)
        std::string owner = token.lexeme;
        if (at("Convert"))
            consume(*node);
        else
            owner = parseTypeKeyword(*node, "NumberType");
        expect(".", *node, "'.' after '" + owner + "'");
        const Token method = current();
        expect("IDENTIFIER", *node, "a method name after '" + owner + ".'");
        const std::string call = owner + "." + method.lexeme;
        AstPtr cast = makeNode(AstKind::Cast, method);
        if (call == "int.Parse" || call == "Convert.ToInt32")
            cast->dataType = "int";
        else if (call == "double.Parse" || call == "Convert.ToDouble")
            cast->dataType = "double";
        else if (call == "float.Parse" || call == "Convert.ToSingle")
            cast->dataType = "float";
        else if (call == "Convert.ToString")
            cast->dataType = "string";
        else if (!hasFailed()) {
            reportError("C# does not know " + call + " (it knows int.Parse, double.Parse, "
                        "float.Parse and Convert.ToInt32 / ToDouble / ToString)", false);
            return nullptr;
        }
        cast->op = owner == "Convert" ? "Convert" : "Parse";   // remembered for semantic checks
        expect("(", *node, "'(' after '" + call + "'");
        adopt(*cast, parseExpr(*node));
        expect(")", *node, "')' to close '" + call + "('");
        return cast;
    }
    if (at("Console")) {
        consume(*node);
        expect(".", *node, "'.' after 'Console'");
        const Token method = current();
        expect("IDENTIFIER", *node, "'ReadLine' after 'Console.'");
        if (!hasFailed() && method.lexeme != "ReadLine") {
            reportError("In an expression C# knows Console.ReadLine(), not Console." +
                            method.lexeme, false);
            return nullptr;
        }
        expect("(", *node, "'(' after 'ReadLine'");
        expect(")", *node, "')' after 'ReadLine(' (it takes no argument)");
        return makeNode(AstKind::InputLine, method);
    }
    if (startsWith("Primary")) {
        AstPtr literal = literalNode(token);
        consume(*node);
        return literal;
    }
    syntaxError("an expression");
    return nullptr;
}

std::string CSharpParser::parseTypeKeyword(ParseTreeNode& parent, const std::string& rule)
{
    ParseTreeNode* node = openRule(parent, rule);
    if (node == nullptr)
        return "";
    const std::string type = current().lexeme;
    consume(*node);
    return type;
}

// MemberOpt → "." IDENTIFIER "(" ArgOpt ")" | ε        x.ToString(), s.Equals(t)
CSharpParser::AstPtr CSharpParser::parseMemberOpt(ParseTreeNode& parent, const Token& receiver)
{
    ParseTreeNode* node = openRule(parent, "MemberOpt");
    if (node == nullptr)
        return nullptr;
    if (!at(".")) {
        addEpsilon(*node);
        return variableNode(receiver);
    }
    consume(*node);
    const Token method = current();
    expect("IDENTIFIER", *node, "a method name after '" + receiver.lexeme + ".'");
    expect("(", *node, "'(' after '" + method.lexeme + "'");
    AstPtr argument = parseArgOpt(*node);
    expect(")", *node, "')' to close '" + method.lexeme + "('");
    if (hasFailed())
        return nullptr;

    if (method.lexeme == "ToString" && !argument) {
        AstPtr cast = makeNode(AstKind::Cast, method);
        cast->dataType = "string";
        cast->children.push_back(variableNode(receiver));
        return cast;
    }
    if (method.lexeme == "Equals" && argument) {
        AstPtr comparison = makeNode(AstKind::Binary, method);
        comparison->op = "==";
        comparison->children.push_back(variableNode(receiver));
        comparison->children.push_back(std::move(argument));
        return comparison;
    }
    reportError("C# does not know the method '" + receiver.lexeme + "." + method.lexeme +
                    "(...)' (it knows ToString() and Equals(other))",
                false);
    return nullptr;
}

// ParenRest → CastType ")" Unary | Expr ")"
// The one LL(1) conflict of C# besides the dangling else: after "(", the token "int" can
// start a cast, (int) x, or an expression, (int.Parse(s)). Real C# has the same ambiguity. One
// more token of lookahead settles it: a cast's type is followed by ")".
CSharpParser::AstPtr CSharpParser::parseParenRest(ParseTreeNode& parent, const Token& open)
{
    ParseTreeNode* node = openRule(parent, "ParenRest");
    if (node == nullptr)
        return nullptr;
    if (startsWith("CastType") && peek(1).lexeme == ")") {
        AstPtr cast = makeNode(AstKind::Cast, open);
        cast->dataType = parseTypeKeyword(*node, "CastType");
        expect(")", *node, "')' after the type of the cast");
        adopt(*cast, parseUnary(*node));
        return cast;
    }
    AstPtr inner = parseExpr(*node);
    expect(")", *node, "')' to close the '(' on line " + std::to_string(open.line));
    return inner;
}
