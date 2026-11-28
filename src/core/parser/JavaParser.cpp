// JavaParser.cpp
// Recursive-descent parser for Java: one function per non-terminal of its grammar.
#include "JavaParser.h"

using namespace parsing;

JavaParser::JavaParser(const std::vector<Token>& tokens)
    : CFamilyParser(tokens, Grammar::forLanguage(Language::Java))
{
}

std::string JavaParser::endOfProgramDescription() const
{
    return "the end of the program after the closing '}' of the class";
}

std::string JavaParser::sharedTypeName(const std::string& keyword) const
{
    if (keyword == "boolean")
        return "bool";
    if (keyword == "String")
        return "string";
    return keyword;
}

std::string JavaParser::typeListForMessages() const
{
    return "int, double, float, char, boolean or String";
}

// Program → ImportList "public" "class" IDENTIFIER "{" MainMethod "}"
JavaParser::AstPtr JavaParser::parseProgram(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Program");
    if (node == nullptr)
        return nullptr;
    parseImportList(*node);
    AstPtr program = makeNode(AstKind::Program, current());
    expect("public", *node, "'public class' (a Java program is one public class)");
    expect("class", *node, "'class' after 'public'");
    expect("IDENTIFIER", *node, "the name of the class");
    expect("{", *node, "'{' to open the class");
    adopt(*program, parseMainMethod(*node));
    expect("}", *node, "'}' to close the class (Java classes contain only main)");
    return program;
}

// ImportList → "import" IDENTIFIER NameRest ";" ImportList | ε
void JavaParser::parseImportList(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ImportList");
    if (node == nullptr)
        return;
    if (!at("import")) {
        addEpsilon(*node);
        return;
    }
    const Token start = current();
    consume(*node);
    std::string name = current().lexeme;
    expect("IDENTIFIER", *node, "a package name after 'import'");
    parseNameRest(*node, name);
    if (name == "java.util.Scanner" || name == "java.util.*")
        importsScanner = true;
    else if (!hasFailed())
        warning(start, "Only java.util.Scanner is used by Java; 'import " + name + "' is ignored");
    expect(";", *node, "';' after the import");
    parseImportList(*node);
}

// NameRest → "." NamePart NameRest | ε        NamePart → IDENTIFIER | "Scanner" | "*"
void JavaParser::parseNameRest(ParseTreeNode& parent, std::string& name)
{
    ParseTreeNode* node = openRule(parent, "NameRest");
    if (node == nullptr)
        return;
    if (!at(".")) {
        addEpsilon(*node);
        return;
    }
    consume(*node);
    ParseTreeNode* part = openRule(*node, "NamePart");
    if (part == nullptr)
        return;
    if (at("IDENTIFIER") || at("Scanner") || at("*")) {
        name += "." + current().lexeme;
        consume(*part);
    } else {
        syntaxError("a name after '.'");
    }
    parseNameRest(*node, name);
}

// MainMethod → "public" "static" "void" IDENTIFIER "(" "String" "[" "]" IDENTIFIER ")" Block
JavaParser::AstPtr JavaParser::parseMainMethod(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MainMethod");
    if (node == nullptr)
        return nullptr;
    expect("public", *node, "'public static void main(String[] args)'");
    expect("static", *node, "'static' (main is 'public static void main')");
    expect("void", *node, "'void' (main returns nothing in Java)");
    if (at("IDENTIFIER") && current().lexeme != "main")
        reportError("The method of a Java program must be called 'main', not '" +
                        current().lexeme + "'", false);
    expect("IDENTIFIER", *node, "'main'");
    expect("(", *node, "'(' after 'main'");
    expect("String", *node, "'String[] args' as the parameter of main");
    expect("[", *node, "'[' in 'String[] args'");
    expect("]", *node, "']' in 'String[] args'");
    expect("IDENTIFIER", *node, "a parameter name (args)");
    expect(")", *node, "')' after the parameter of main");
    return parseBlock(*node);
}

// Stmt → Declaration | ScannerDecl | AssignStmt | IfStmt | WhileStmt | ForStmt
//      | SystemStmt | ReturnStmt | Block
JavaParser::AstPtr JavaParser::parseStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Stmt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Declaration"))
        return parseDeclaration(*node);
    if (startsWith("ScannerDecl")) {
        // The Scanner only says where input comes from: it leaves nothing in the AST.
        parseScannerDecl(*node);
        return nullptr;
    }
    if (startsWith("AssignStmt"))
        return parseAssignStmt(*node);
    if (startsWith("IfStmt"))
        return parseIfStmt(*node);
    if (startsWith("WhileStmt"))
        return parseWhileStmt(*node);
    if (startsWith("ForStmt"))
        return parseForStmt(*node);
    if (startsWith("SystemStmt"))
        return parseSystemStmt(*node);
    if (startsWith("ReturnStmt"))
        return parseReturnStmt(*node);
    if (startsWith("Block"))
        return parseBlock(*node);
    syntaxError("a statement");
    return nullptr;
}

// ScannerDecl → "Scanner" IDENTIFIER "=" "new" "Scanner" "(" "System" "." IDENTIFIER ")" ";"
void JavaParser::parseScannerDecl(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ScannerDecl");
    if (node == nullptr)
        return;
    const Token start = current();
    expect("Scanner", *node, "'Scanner'");
    const std::string name = current().lexeme;
    expect("IDENTIFIER", *node, "a name for the Scanner");
    expect("=", *node, "'=' after the Scanner's name");
    expect("new", *node, "'new Scanner(System.in)'");
    expect("Scanner", *node, "'Scanner' after 'new'");
    expect("(", *node, "'(' after 'new Scanner'");
    expect("System", *node, "'System.in' (Java reads the keyboard)");
    expect(".", *node, "'.' in 'System.in'");
    if (at("IDENTIFIER") && current().lexeme != "in")
        reportError("A Java Scanner reads System.in, not System." + current().lexeme, false);
    expect("IDENTIFIER", *node, "'in'");
    expect(")", *node, "')' after 'System.in'");
    expect(";", *node, "';' after the Scanner declaration");
    if (!hasFailed() && !importsScanner)
        warning(start, "Java needs 'import java.util.Scanner;' before using Scanner "
                       "(Java accepts it without)");
    scanners.insert(name);
}

// SystemStmt → "System" "." IDENTIFIER SystemTail ";"
// SystemTail → "." IDENTIFIER "(" ArgOpt ")"      System.out.println(...) / print(...)
//            | "(" Expr ")"                       System.exit(code)
JavaParser::AstPtr JavaParser::parseSystemStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "SystemStmt");
    if (node == nullptr)
        return nullptr;
    const Token start = current();
    expect("System", *node, "'System'");
    expect(".", *node, "'.' after 'System'");
    const Token member = current();
    expect("IDENTIFIER", *node, "'out' or 'exit' after 'System.'");

    ParseTreeNode* tail = openRule(*node, "SystemTail");
    if (tail == nullptr)
        return nullptr;
    AstPtr statement;
    if (at(".")) {
        if (member.lexeme != "out") {
            reportError("Java knows System.out and System.exit, not System." + member.lexeme, false);
            return nullptr;
        }
        consume(*tail);
        const Token method = current();
        expect("IDENTIFIER", *tail, "'println' or 'print' after 'System.out.'");
        if (!hasFailed() && method.lexeme != "println" && method.lexeme != "print") {
            reportError("Java prints with System.out.println or System.out.print, not "
                        "System.out." + method.lexeme, false);
            return nullptr;
        }
        statement = makeNode(AstKind::Print, start);
        expect("(", *tail, "'(' after '" + method.lexeme + "'");
        AstPtr value = parseArgOpt(*tail);
        if (!value && method.lexeme == "print" && !hasFailed()) {
            syntaxError("a value to print (System.out.print needs one)");
            return nullptr;
        }
        adopt(*statement, std::move(value));
        if (method.lexeme == "println")
            statement->children.push_back(makeNode(AstKind::Endl, method));
        expect(")", *tail, "')' to close '" + method.lexeme + "('");
    } else if (at("(")) {
        if (member.lexeme != "exit") {
            reportError("Java knows System.out and System.exit, not System." + member.lexeme, false);
            return nullptr;
        }
        statement = makeNode(AstKind::Return, start);
        consume(*tail);
        adopt(*statement, parseExpr(*tail));
        expect(")", *tail, "')' after the exit code");
    } else {
        syntaxError("'.' or '(' after 'System." + member.lexeme + "'");
        return nullptr;
    }
    expect(";", *node, "';' at the end of the statement");
    return statement;
}

// ArgOpt → Expr | ε
JavaParser::AstPtr JavaParser::parseArgOpt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ArgOpt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Expr"))
        return parseExpr(*node);
    addEpsilon(*node);
    return nullptr;
}

// ReturnStmt → "return" ";"     (main is void: return just ends the program, exit code 0)
JavaParser::AstPtr JavaParser::parseReturnStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ReturnStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr returnNode = makeNode(AstKind::Return, current());
    expect("return", *node, "'return'");
    expect(";", *node, "';' after 'return' (main is void: use System.exit(code) for an exit code)");
    return returnNode;
}

// Primary → INT_LITERAL | FLOAT_LITERAL | STRING_LITERAL | CHAR_LITERAL | "true" | "false"
//         | IDENTIFIER MemberOpt | LibraryClass "." IDENTIFIER "(" Expr ")" | "(" ParenRest
JavaParser::AstPtr JavaParser::parsePrimary(ParseTreeNode& parent)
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
    if (startsWith("LibraryClass")) {
        const std::string library = parseLibraryClass(*node);
        expect(".", *node, "'.' after '" + library + "'");
        const Token method = current();
        expect("IDENTIFIER", *node, "a method name after '" + library + ".'");
        AstPtr cast = makeNode(AstKind::Cast, method);
        const std::string call = library + "." + method.lexeme;
        if (call == "Integer.parseInt")
            cast->dataType = "int";
        else if (call == "Double.parseDouble")
            cast->dataType = "double";
        else if (call == "Float.parseFloat")
            cast->dataType = "float";
        else if (call == "String.valueOf")
            cast->dataType = "string";
        else if (!hasFailed()) {
            reportError("Java does not know " + call + " (it knows Integer.parseInt, "
                        "Double.parseDouble, Float.parseFloat and String.valueOf)", false);
            return nullptr;
        }
        expect("(", *node, "'(' after '" + call + "'");
        adopt(*cast, parseExpr(*node));
        expect(")", *node, "')' to close '" + call + "('");
        return cast;
    }
    if (startsWith("Primary")) {
        AstPtr literal = literalNode(token);
        consume(*node);
        return literal;
    }
    syntaxError("an expression");
    return nullptr;
}

// LibraryClass → "Integer" | "Double" | "Float" | "String"
std::string JavaParser::parseLibraryClass(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "LibraryClass");
    if (node == nullptr)
        return "";
    const std::string name = current().lexeme;
    consume(*node);
    return name;
}

// MemberOpt → "." IDENTIFIER "(" ArgOpt ")" | ε
// sc.nextInt() and friends read input; s.equals(t) compares two strings by their text.
JavaParser::AstPtr JavaParser::parseMemberOpt(ParseTreeNode& parent, const Token& receiver)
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

    const std::string& name = method.lexeme;
    if (scanners.count(receiver.lexeme)) {
        AstPtr read = makeNode(name == "nextLine" ? AstKind::InputLine : AstKind::InputToken, method);
        if (name == "nextInt")         read->dataType = "int";
        else if (name == "nextDouble") read->dataType = "double";
        else if (name == "nextFloat")  read->dataType = "float";
        else if (name == "next")       read->dataType = "string";
        else if (name != "nextLine") {
            reportError("Java reads input with nextInt(), nextDouble(), nextFloat(), next() "
                        "or nextLine(), not " + name + "()", false);
            return nullptr;
        }
        if (argument) {
            reportError(name + "() takes no argument", false);
            return nullptr;
        }
        return read;
    }
    if (name == "equals") {
        if (!argument) {
            reportError("equals needs the string to compare with: " + receiver.lexeme + ".equals(other)", false);
            return nullptr;
        }
        AstPtr comparison = makeNode(AstKind::Binary, method);
        comparison->op = "==";
        comparison->value = "equals";   // compares text (Java's == on Strings would not)
        comparison->children.push_back(variableNode(receiver));
        comparison->children.push_back(std::move(argument));
        return comparison;
    }
    reportError("Java does not know the method '" + receiver.lexeme + "." + name +
                    "()' (a Scanner reads input with nextInt() and the like; strings are "
                    "compared with equals)",
                false);
    return nullptr;
}

// ParenRest → CastType ")" Unary | Expr ")"
JavaParser::AstPtr JavaParser::parseParenRest(ParseTreeNode& parent, const Token& open)
{
    ParseTreeNode* node = openRule(parent, "ParenRest");
    if (node == nullptr)
        return nullptr;
    if (startsWith("CastType")) {
        AstPtr cast = makeNode(AstKind::Cast, open);
        cast->dataType = parseCastType(*node);
        expect(")", *node, "')' after the type of the cast");
        adopt(*cast, parseUnary(*node));
        return cast;
    }
    AstPtr inner = parseExpr(*node);
    expect(")", *node, "')' to close the '(' on line " + std::to_string(open.line));
    return inner;
}

// CastType → "int" | "double" | "float" | "char"
std::string JavaParser::parseCastType(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "CastType");
    if (node == nullptr)
        return "";
    const std::string type = current().lexeme;
    consume(*node);
    return type;
}
