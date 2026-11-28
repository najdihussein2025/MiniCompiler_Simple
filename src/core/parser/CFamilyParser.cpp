// CFamilyParser.cpp
// The parsing rules C++, Java and C# share: blocks, declarations, if, while,
// for and all expressions.
#include "CFamilyParser.h"

using namespace parsing;

namespace {

// In C++, Java and C# a literal such as 2.5 has type double; 2.5f is a float (Java and
// C# only: the C++ lexer has no suffix).
std::string literalTypeOf(const std::string& terminal, const std::string& lexeme)
{
    if (terminal == "INT_LITERAL")
        return "int";
    if (terminal == "FLOAT_LITERAL") {
        const char last = lexeme.empty() ? ' ' : lexeme.back();
        return last == 'f' || last == 'F' ? "float" : "double";
    }
    if (terminal == "STRING_LITERAL")
        return "string";
    if (terminal == "CHAR_LITERAL")
        return "char";
    return "bool";
}

} // namespace

CFamilyParser::CFamilyParser(const std::vector<Token>& tokens, const Grammar& grammarData)
    : ParserBase(tokens, grammarData)
{
}

// Block → "{" StmtList "}"
CFamilyParser::AstPtr CFamilyParser::parseBlock(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Block");
    if (node == nullptr)
        return nullptr;
    const int openingLine = current().line;
    AstPtr block = makeNode(AstKind::Block, current());
    expect("{", *node, "'{' to open a block");
    parseStmtList(*node, *block);
    expect("}", *node, "'}' to close the block opened on line " + std::to_string(openingLine));
    return block;
}

// StmtList → Stmt StmtList | ε
// Written as recursion, not a loop, so that the parse tree has exactly the grammar's shape.
void CFamilyParser::parseStmtList(ParseTreeNode& parent, AstNode& block)
{
    ParseTreeNode* node = openRule(parent, "StmtList");
    if (node == nullptr)
        return;
    if (startsWith("Stmt")) {
        adopt(block, parseStmt(*node));
        parseStmtList(*node, block);
    } else if (at("}") || at("$")) {
        // "}" is FOLLOW(StmtList). At end of input, Block then reports the missing "}".
        addEpsilon(*node);
    } else {
        syntaxError("a statement");
    }
}

// Declaration → Type IDENTIFIER InitOpt ";"
CFamilyParser::AstPtr CFamilyParser::parseDeclaration(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Declaration");
    if (node == nullptr)
        return nullptr;
    const std::string typeKeyword = current().lexeme;
    const std::string type = parseType(*node);
    AstPtr declaration = makeNode(AstKind::VarDecl, current());   // positioned on the name
    declaration->dataType = type;
    declaration->name = current().lexeme;
    expect("IDENTIFIER", *node, "a variable name after '" + typeKeyword + "'");
    adopt(*declaration, parseInitOpt(*node));
    expect(";", *node, "';' after the declaration of '" + declaration->name + "'");
    return declaration;
}

// Type → one of the language's type keywords
std::string CFamilyParser::parseType(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Type");
    if (node == nullptr)
        return "";
    const std::string typeName = current().lexeme;
    if (startsWith("Type")) {
        onTypeKeyword(current());
        consume(*node);
    } else {
        syntaxError("a type (" + typeListForMessages() + ")");
    }
    return sharedTypeName(typeName);
}

// InitOpt → "=" Expr | ε
// When there is no "=", we take ε without checking FOLLOW(InitOpt) = { ";" }: the caller then
// reports "Expected ';' after the declaration of 'x'", which names the real problem.
CFamilyParser::AstPtr CFamilyParser::parseInitOpt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "InitOpt");
    if (node == nullptr)
        return nullptr;
    if (at("=")) {
        consume(*node);
        return parseExpr(*node);
    }
    addEpsilon(*node);
    return nullptr;
}

// AssignStmt → Assignment ";"
CFamilyParser::AstPtr CFamilyParser::parseAssignStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "AssignStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr assignment = parseAssignment(*node);
    const std::string target = assignment ? assignment->name : "";
    expect(";", *node, "';' after the assignment to '" + target + "'");
    return assignment;
}

// Assignment → IDENTIFIER AssignTail
CFamilyParser::AstPtr CFamilyParser::parseAssignment(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Assignment");
    if (node == nullptr)
        return nullptr;
    AstPtr assignment = makeNode(AstKind::Assign, current());
    assignment->name = current().lexeme;
    expect("IDENTIFIER", *node, "a variable name");
    parseAssignTail(*node, *assignment);
    return assignment;
}

// AssignTail → "=" Expr | "+=" Expr | "-=" Expr | "*=" Expr | "/=" Expr | "%=" Expr | "++" | "--"
void CFamilyParser::parseAssignTail(ParseTreeNode& parent, AstNode& assignment)
{
    ParseTreeNode* node = openRule(parent, "AssignTail");
    if (node == nullptr)
        return;
    assignment.op = current().lexeme;
    if (at("++") || at("--")) {
        consume(*node);
    } else if (startsWith("AssignTail")) {
        consume(*node);
        adopt(assignment, parseExpr(*node));
    } else {
        syntaxError("an assignment operator (=, +=, -=, *=, /=, %=, ++ or --) after '"
                    + assignment.name + "'");
    }
}

// IfStmt → "if" "(" Expr ")" Stmt ElsePart
CFamilyParser::AstPtr CFamilyParser::parseIfStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "IfStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr ifNode = makeNode(AstKind::If, current());
    expect("if", *node, "'if'");
    expect("(", *node, "'(' after 'if'");
    adopt(*ifNode, parseExpr(*node));
    expect(")", *node, "')' to close the condition of 'if'");
    adopt(*ifNode, parseStmt(*node));
    adopt(*ifNode, parseElsePart(*node));
    return ifNode;
}

// ElsePart → "else" Stmt | ε
// The dangling else: "else" is both in FIRST(ElsePart) and in FOLLOW(ElsePart), the only LL(1)
// conflict of these grammars. We always take the "else" production when we see "else", which
// attaches it to the nearest if that has no else yet, exactly as C++, Java and C# do.
CFamilyParser::AstPtr CFamilyParser::parseElsePart(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ElsePart");
    if (node == nullptr)
        return nullptr;
    if (at("else")) {
        consume(*node);
        return parseStmt(*node);
    }
    addEpsilon(*node);
    return nullptr;
}

// WhileStmt → "while" "(" Expr ")" Stmt
CFamilyParser::AstPtr CFamilyParser::parseWhileStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "WhileStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr loop = makeNode(AstKind::While, current());
    expect("while", *node, "'while'");
    expect("(", *node, "'(' after 'while'");
    adopt(*loop, parseExpr(*node));
    expect(")", *node, "')' to close the condition of 'while'");
    adopt(*loop, parseStmt(*node));
    return loop;
}

// ForStmt → "for" "(" ForInit Expr ";" Assignment ")" Stmt
// ForInit already ends with its own ";", so only the condition needs one here.
CFamilyParser::AstPtr CFamilyParser::parseForStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ForStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr loop = makeNode(AstKind::For, current());
    expect("for", *node, "'for'");
    expect("(", *node, "'(' after 'for'");
    adopt(*loop, parseForInit(*node));
    adopt(*loop, parseExpr(*node));
    expect(";", *node, "';' after the condition of the for loop");
    adopt(*loop, parseAssignment(*node));
    expect(")", *node, "')' after the update part of the for loop");
    adopt(*loop, parseStmt(*node));
    return loop;
}

// ForInit → Declaration | AssignStmt
CFamilyParser::AstPtr CFamilyParser::parseForInit(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ForInit");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Declaration"))
        return parseDeclaration(*node);
    if (startsWith("AssignStmt"))
        return parseAssignStmt(*node);
    syntaxError("a declaration or an assignment at the start of the for loop");
    return nullptr;
}

// Expressions.
// One level per precedence, from loosest (||) to tightest (unary, primary). Each level is
// "Level → NextLevel LevelTail", the left-recursion-free form of "Level → Level op NextLevel".

// Expr → OrExpr
CFamilyParser::AstPtr CFamilyParser::parseExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Expr");
    if (node == nullptr)
        return nullptr;
    return parseOrExpr(*node);
}

// OrExpr → AndExpr OrTail
CFamilyParser::AstPtr CFamilyParser::parseOrExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "OrExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseAndExpr(*node);
    return parseOrTail(*node, std::move(left));
}

// OrTail → "||" AndExpr OrTail | ε
CFamilyParser::AstPtr CFamilyParser::parseOrTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "OrTail", {"||"}, &CFamilyParser::parseAndExpr,
                             std::move(left));
}

// AndExpr → EqExpr AndTail
CFamilyParser::AstPtr CFamilyParser::parseAndExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "AndExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseEqExpr(*node);
    return parseAndTail(*node, std::move(left));
}

// AndTail → "&&" EqExpr AndTail | ε
CFamilyParser::AstPtr CFamilyParser::parseAndTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "AndTail", {"&&"}, &CFamilyParser::parseEqExpr,
                             std::move(left));
}

// EqExpr → RelExpr EqTail
CFamilyParser::AstPtr CFamilyParser::parseEqExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "EqExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseRelExpr(*node);
    return parseEqTail(*node, std::move(left));
}

// EqTail → "==" RelExpr EqTail | "!=" RelExpr EqTail | ε
CFamilyParser::AstPtr CFamilyParser::parseEqTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "EqTail", {"==", "!="}, &CFamilyParser::parseRelExpr,
                             std::move(left));
}

// RelExpr → AddExpr RelTail
CFamilyParser::AstPtr CFamilyParser::parseRelExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "RelExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseAddExpr(*node);
    return parseRelTail(*node, std::move(left));
}

// RelTail → ("<" | ">" | "<=" | ">=") AddExpr RelTail | ε
CFamilyParser::AstPtr CFamilyParser::parseRelTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "RelTail", {"<", ">", "<=", ">="},
                             &CFamilyParser::parseAddExpr, std::move(left));
}

// AddExpr → MulExpr AddTail
CFamilyParser::AstPtr CFamilyParser::parseAddExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "AddExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseMulExpr(*node);
    return parseAddTail(*node, std::move(left));
}

// AddTail → ("+" | "-") MulExpr AddTail | ε
CFamilyParser::AstPtr CFamilyParser::parseAddTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "AddTail", {"+", "-"}, &CFamilyParser::parseMulExpr,
                             std::move(left));
}

// MulExpr → Unary MulTail
CFamilyParser::AstPtr CFamilyParser::parseMulExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "MulExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseUnary(*node);
    return parseMulTail(*node, std::move(left));
}

// MulTail → ("*" | "/" | "%") Unary MulTail | ε
CFamilyParser::AstPtr CFamilyParser::parseMulTail(ParseTreeNode& parent, AstPtr left)
{
    return parseOperatorTail(parent, "MulTail", {"*", "/", "%"}, &CFamilyParser::parseUnary,
                             std::move(left));
}

// Shared body of every tail rule:   Tail → op Operand Tail | ε
// Removing left recursion made the grammar right-recursive, but "a - b - c" must still mean
// (a - b) - c. So the tree built so far (`left`) becomes the left child of the new operator,
// and that combined tree is handed to the next tail as its `left`. The AST grows to the left.
CFamilyParser::AstPtr CFamilyParser::parseOperatorTail(ParseTreeNode& parent,
                                                       const std::string& tailName,
                                                       const std::vector<std::string>& operators,
                                                       SubParser parseOperand, AstPtr left)
{
    ParseTreeNode* node = openRule(parent, tailName);
    if (node == nullptr)
        return nullptr;
    for (const std::string& op : operators) {
        if (!at(op))
            continue;
        AstPtr binary = makeNode(AstKind::Binary, current());
        binary->op = op;
        consume(*node);
        AstPtr right = (this->*parseOperand)(*node);
        adopt(*binary, std::move(left));
        adopt(*binary, std::move(right));
        return parseOperatorTail(*node, tailName, operators, parseOperand, std::move(binary));
    }
    addEpsilon(*node);
    return left;
}

// Unary → "!" Unary | "-" Unary | Primary
CFamilyParser::AstPtr CFamilyParser::parseUnary(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Unary");
    if (node == nullptr)
        return nullptr;
    if (at("!") || at("-")) {
        AstPtr unary = makeNode(AstKind::Unary, current());
        unary->op = current().lexeme;
        consume(*node);
        adopt(*unary, parseUnary(*node));
        return unary;
    }
    return parsePrimary(*node);
}

CFamilyParser::AstPtr CFamilyParser::literalNode(const Token& token)
{
    AstPtr literal = makeNode(AstKind::Literal, token);
    literal->value = token.lexeme;
    literal->dataType = literalTypeOf(terminalOf(token), token.lexeme);
    return literal;
}
