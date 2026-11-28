// PythonParser.cpp
// Recursive-descent parser for Python: one function per non-terminal of its grammar.
#include "PythonParser.h"

using namespace parsing;

namespace {

std::unique_ptr<AstNode> intLiteral(const std::string& value, const Token& where)
{
    auto literal = makeNode(AstKind::Literal, where);
    literal->value = value;
    literal->dataType = "int";
    return literal;
}

std::unique_ptr<AstNode> stringLiteral(const std::string& lexeme, const Token& where)
{
    auto literal = makeNode(AstKind::Literal, where);
    literal->value = lexeme;
    literal->dataType = "string";
    return literal;
}

std::unique_ptr<AstNode> clone(const AstNode& node)
{
    auto copy = std::make_unique<AstNode>();
    copy->kind = node.kind;
    copy->name = node.name;
    copy->op = node.op;
    copy->value = node.value;
    copy->dataType = node.dataType;
    copy->text = node.text;
    copy->type = node.type;
    copy->line = node.line;
    copy->column = node.column;
    for (const auto& child : node.children)
        copy->children.push_back(clone(*child));
    return copy;
}

bool hasInput(const AstNode& node)
{
    if (node.kind == AstKind::InputLine)
        return true;
    for (const auto& child : node.children) {
        if (hasInput(*child))
            return true;
    }
    return false;
}

} // namespace

PythonParser::PythonParser(const std::vector<Token>& tokens)
    : ParserBase(tokens, Grammar::forLanguage(Language::Python))
{
}

bool PythonParser::reportedAfterPrevious(const std::string& terminal) const
{
    return terminal == ")" || terminal == ":" || terminal == "NEWLINE";
}

// Program → StmtList
PythonParser::AstPtr PythonParser::parseProgram(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Program");
    if (node == nullptr)
        return nullptr;
    AstPtr program = makeNode(AstKind::Program, current());
    AstPtr body = makeNode(AstKind::Block, current());
    parseStmtList(*node, *body);
    if (!hasFailed() && at("DEDENT"))
        syntaxError("a statement");
    program->children.push_back(std::move(body));
    return program;
}

// StmtList → Stmt StmtList | ε          FOLLOW(StmtList) = { DEDENT, $ }
void PythonParser::parseStmtList(ParseTreeNode& parent, AstNode& block)
{
    ParseTreeNode* node = openRule(parent, "StmtList");
    if (node == nullptr)
        return;
    if (startsWith("Stmt")) {
        adopt(block, parseStmt(*node));
        parseStmtList(*node, block);
    } else if (at("DEDENT") || at("$")) {
        addEpsilon(*node);
    } else if (at("INDENT")) {
        syntaxError("a statement", false, "this line is indented, but no block was opened by ':'");
    } else {
        syntaxError("a statement");
    }
}

// Stmt → SimpleStmt NEWLINE | IfStmt | WhileStmt | ForStmt
PythonParser::AstPtr PythonParser::parseStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Stmt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("IfStmt"))
        return parseIfStmt(*node);
    if (startsWith("WhileStmt"))
        return parseWhileStmt(*node);
    if (startsWith("ForStmt"))
        return parseForStmt(*node);
    if (startsWith("SimpleStmt")) {
        AstPtr statement = parseSimpleStmt(*node);
        expect("NEWLINE", *node, "the end of the line after the statement (one statement per line)");
        return statement;
    }
    syntaxError("a statement");
    return nullptr;
}

// SimpleStmt → IDENTIFIER IdentTail | PrintStmt | "pass" | "exit" "(" ArgOpt ")"
//            | "import" IDENTIFIER
PythonParser::AstPtr PythonParser::parseSimpleStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "SimpleStmt");
    if (node == nullptr)
        return nullptr;
    const Token token = current();
    if (at("IDENTIFIER")) {
        consume(*node);
        return parseIdentTail(*node, token);
    }
    if (startsWith("PrintStmt"))
        return parsePrintStmt(*node);
    if (at("pass")) {
        consume(*node);
        return nullptr;   // nothing to do
    }
    if (at("exit")) {
        consume(*node);
        AstPtr exit = makeNode(AstKind::Return, token);
        expect("(", *node, "'(' after 'exit'");
        adopt(*exit, parseArgOpt(*node));
        expect(")", *node, "')' after the exit code");
        return exit;
    }
    if (at("import")) {
        consume(*node);
        const Token module = current();
        expect("IDENTIFIER", *node, "a module name after 'import'");
        if (!hasFailed() && module.lexeme != "sys") {
            reportError("Python can only 'import sys' (for sys.exit), not '" + module.lexeme + "'",
                        false);
            return nullptr;
        }
        importsSys = true;
        return nullptr;
    }
    syntaxError("a statement");
    return nullptr;
}

// IdentTail → AssignOp Expr | "." "exit" "(" ArgOpt ")"
PythonParser::AstPtr PythonParser::parseIdentTail(ParseTreeNode& parent, const Token& name)
{
    ParseTreeNode* node = openRule(parent, "IdentTail");
    if (node == nullptr)
        return nullptr;
    if (at(".")) {
        consume(*node);
        if (!at("exit") || name.lexeme != "sys") {
            reportError("Python knows sys.exit(code), not " + name.lexeme + "." +
                            current().lexeme, false);
            return nullptr;
        }
        consume(*node);
        if (!hasFailed() && !importsSys) {
            reportError("'sys' is not defined: write 'import sys' before using sys.exit", false);
            return nullptr;
        }
        AstPtr exit = makeNode(AstKind::Return, name);
        expect("(", *node, "'(' after 'sys.exit'");
        adopt(*exit, parseArgOpt(*node));
        expect(")", *node, "')' after the exit code");
        return exit;
    }
    if (at("(")) {
        reportError("Python does not know the function '" + name.lexeme + "' (it knows print, "
                    "input, int, float, str, range and exit)", false);
        return nullptr;
    }
    if (!startsWith("AssignOp")) {
        syntaxError("'=' (an assignment) after '" + name.lexeme + "'");
        return nullptr;
    }
    const Token opToken = current();
    const std::string op = parseAssignOp(*node);
    AstPtr value = parseExpr(*node);

    AstPtr assignment = makeNode(AstKind::Assign, name);
    assignment->name = name.lexeme;
    assignment->op = "=";
    if (op == "=") {
        adopt(*assignment, std::move(value));
        return assignment;
    }
    // x op= e means x = x op e, with Python's own operators. The original operator is kept in
    // `value` so a C-family generator can write `x += e` again when it means the same.
    assignment->value = op;
    AstPtr binary = makeNode(AstKind::Binary, opToken);
    const std::string base = op.substr(0, op.size() - 1);
    binary->op = base == "/" ? "real/" : base == "//" ? "floor/" : base == "%" ? "floor%" : base;
    binary->children.push_back(variableNode(name));
    adopt(*binary, std::move(value));
    assignment->children.push_back(std::move(binary));
    return assignment;
}

// AssignOp → "=" | "+=" | "-=" | "*=" | "/=" | "//=" | "%="
std::string PythonParser::parseAssignOp(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "AssignOp");
    if (node == nullptr)
        return "";
    const std::string op = current().lexeme;
    consume(*node);
    return op;
}

// PrintStmt → "print" "(" PrintArgs ")"
PythonParser::AstPtr PythonParser::parsePrintStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "PrintStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr print = makeNode(AstKind::Print, current());
    expect("print", *node, "'print'");
    expect("(", *node, "'(' after 'print'");
    parsePrintArgs(*node, *print);
    expect(")", *node, "')' to close 'print('");
    return print;
}

// PrintArgs → PrintArg PrintRest | ε      PrintRest → "," PrintArg PrintRest | ε
// PrintArg → Expr KeywordValue           KeywordValue → "=" Expr | ε
// The values are printed separated by sep (default " ") and followed by end (default a newline).
void PythonParser::parsePrintArgs(ParseTreeNode& parent, AstNode& print)
{
    ParseTreeNode* node = openRule(parent, "PrintArgs");
    if (node == nullptr)
        return;
    std::vector<AstPtr> values;
    AstPtr separator;
    AstPtr end;
    bool sawKeyword = false;

    ParseTreeNode* list = node;
    bool first = true;
    while (!hasFailed()) {
        if (first && !startsWith("PrintArg")) {
            addEpsilon(*node);
            break;
        }
        if (!first) {
            ParseTreeNode* rest = openRule(*list, "PrintRest");
            if (rest == nullptr)
                return;
            list = rest;
            if (!at(",")) {
                addEpsilon(*rest);
                break;
            }
            consume(*rest);
        }
        first = false;

        ParseTreeNode* argument = openRule(*list, "PrintArg");
        if (argument == nullptr)
            return;
        AstPtr value = parseExpr(*argument);
        ParseTreeNode* keyword = openRule(*argument, "KeywordValue");
        if (keyword == nullptr)
            return;
        if (!at("=")) {
            addEpsilon(*keyword);
            if (sawKeyword) {
                reportError("A value to print cannot come after sep= or end=", false);
                return;
            }
            values.push_back(std::move(value));
            continue;
        }
        consume(*keyword);
        const Token literal = current();
        AstPtr keywordValue = parseExpr(*keyword);
        const bool isName = value && value->kind == AstKind::Variable &&
                            (value->name == "sep" || value->name == "end");
        if (!isName) {
            reportError("print() only accepts the keywords sep= and end=", false);
            return;
        }
        if (!keywordValue || keywordValue->kind != AstKind::Literal ||
            literal.type != TokenType::StringLiteral) {
            reportError("Python needs a string literal after " + value->name + "=", false);
            return;
        }
        sawKeyword = true;
        (value->name == "sep" ? separator : end) = std::move(keywordValue);
    }

    Token where;
    where.line = print.line;
    where.column = print.column;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            if (!separator)
                print.children.push_back(stringLiteral("\" \"", where));
            else if (separator->value.size() > 2)
                print.children.push_back(clone(*separator));
        }
        print.children.push_back(std::move(values[i]));
    }
    if (!end) {
        print.children.push_back(makeNode(AstKind::Endl, previous()));
    } else if (end->value.size() > 2) {
        print.children.push_back(std::move(end));
    }

    // "found:", " " and "x" printed one after the other are one piece of text: join string
    // literals that follow each other (when they use the same quotes, their bodies just join).
    std::vector<AstPtr> merged;
    for (auto& item : print.children) {
        AstNode* last = merged.empty() ? nullptr : merged.back().get();
        const bool joinable = last != nullptr && last->kind == AstKind::Literal &&
                              item->kind == AstKind::Literal && last->dataType == "string" &&
                              item->dataType == "string" && !last->value.empty() &&
                              !item->value.empty() && last->value.front() == item->value.front();
        if (joinable)
            last->value = last->value.substr(0, last->value.size() - 1) + item->value.substr(1);
        else
            merged.push_back(std::move(item));
    }
    print.children = std::move(merged);
}

// ArgOpt → Expr | ε
PythonParser::AstPtr PythonParser::parseArgOpt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ArgOpt");
    if (node == nullptr)
        return nullptr;
    if (startsWith("Expr"))
        return parseExpr(*node);
    addEpsilon(*node);
    return nullptr;
}

// IfStmt → "if" Expr ":" Suite ElsePart
PythonParser::AstPtr PythonParser::parseIfStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "IfStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr ifNode = makeNode(AstKind::If, current());
    expect("if", *node, "'if'");
    adopt(*ifNode, parseExpr(*node));
    expect(":", *node, "':' after the condition of 'if'");
    adopt(*ifNode, parseSuite(*node));
    adopt(*ifNode, parseElsePart(*node));
    return ifNode;
}

// ElsePart → "elif" Expr ":" Suite ElsePart | "else" ":" Suite | ε
// Unlike the C family there is no dangling else: indentation says which if an else belongs to.
PythonParser::AstPtr PythonParser::parseElsePart(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ElsePart");
    if (node == nullptr)
        return nullptr;
    if (at("elif")) {
        AstPtr ifNode = makeNode(AstKind::If, current());
        consume(*node);
        adopt(*ifNode, parseExpr(*node));
        expect(":", *node, "':' after the condition of 'elif'");
        adopt(*ifNode, parseSuite(*node));
        adopt(*ifNode, parseElsePart(*node));
        return ifNode;
    }
    if (at("else")) {
        consume(*node);
        expect(":", *node, "':' after 'else'");
        return parseSuite(*node);
    }
    addEpsilon(*node);
    return nullptr;
}

// WhileStmt → "while" Expr ":" Suite
PythonParser::AstPtr PythonParser::parseWhileStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "WhileStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr loop = makeNode(AstKind::While, current());
    expect("while", *node, "'while'");
    adopt(*loop, parseExpr(*node));
    expect(":", *node, "':' after the condition of 'while'");
    adopt(*loop, parseSuite(*node));
    return loop;
}

// ForStmt → "for" IDENTIFIER "in" "range" "(" Expr RangeRest ")" ":" Suite
// RangeRest → "," Expr RangeStep | ε          RangeStep → "," Expr | ε
PythonParser::AstPtr PythonParser::parseForStmt(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ForStmt");
    if (node == nullptr)
        return nullptr;
    AstPtr loop = makeNode(AstKind::ForRange, current());
    expect("for", *node, "'for'");
    const Token variable = current();
    loop->name = variable.lexeme;
    expect("IDENTIFIER", *node, "the loop variable after 'for'");
    expect("in", *node, "'in' after the loop variable");
    expect("range", *node, "'range(...)' (a Python for loop counts with range)");
    const Token open = current();
    expect("(", *node, "'(' after 'range'");
    AstPtr first = parseExpr(*node);

    AstPtr start = intLiteral("0", open);
    AstPtr stop = std::move(first);
    AstPtr step = intLiteral("1", open);
    ParseTreeNode* rest = openRule(*node, "RangeRest");
    if (rest == nullptr)
        return nullptr;
    if (at(",")) {
        consume(*rest);
        start = std::move(stop);
        stop = parseExpr(*rest);
        ParseTreeNode* stepRule = openRule(*rest, "RangeStep");
        if (stepRule == nullptr)
            return nullptr;
        if (at(",")) {
            consume(*stepRule);
            step = parseExpr(*stepRule);
        } else {
            addEpsilon(*stepRule);
        }
    } else {
        addEpsilon(*rest);
    }
    expect(")", *node, "')' to close 'range('");
    expect(":", *node, "':' after 'range(...)'");
    adopt(*loop, std::move(start));
    adopt(*loop, std::move(stop));
    adopt(*loop, std::move(step));
    adopt(*loop, parseSuite(*node));
    return loop;
}

// Suite → SimpleStmt NEWLINE | NEWLINE INDENT Stmt StmtList DEDENT
PythonParser::AstPtr PythonParser::parseSuite(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Suite");
    if (node == nullptr)
        return nullptr;
    AstPtr block = makeNode(AstKind::Block, current());
    if (startsWith("SimpleStmt")) {
        adopt(*block, parseSimpleStmt(*node));
        expect("NEWLINE", *node, "the end of the line");
        return block;
    }
    expect("NEWLINE", *node, "a new line after ':'");
    if (!hasFailed() && !at("INDENT")) {
        syntaxError("an indented block after ':'");
        return nullptr;
    }
    expect("INDENT", *node, "an indented block");
    if (!hasFailed() && !startsWith("Stmt")) {
        syntaxError("a statement in the indented block");
        return nullptr;
    }
    adopt(*block, parseStmt(*node));
    parseStmtList(*node, *block);
    expect("DEDENT", *node, "the end of the indented block");
    return block;
}

// Expressions, loosest first: or, and, not, comparisons, + -, * / // %, unary -, atoms.

// Expr → OrTest
PythonParser::AstPtr PythonParser::parseExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Expr");
    if (node == nullptr)
        return nullptr;
    return parseOrTest(*node);
}

// OrTest → AndTest OrTail        OrTail → "or" AndTest OrTail | ε
PythonParser::AstPtr PythonParser::parseOrTest(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "OrTest");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseAndTest(*node);
    return parseOperatorTail(*node, "OrTail", {"or"}, {"||"}, &PythonParser::parseAndTest,
                             std::move(left));
}

// AndTest → NotTest AndTail      AndTail → "and" NotTest AndTail | ε
PythonParser::AstPtr PythonParser::parseAndTest(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "AndTest");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseNotTest(*node);
    return parseOperatorTail(*node, "AndTail", {"and"}, {"&&"}, &PythonParser::parseNotTest,
                             std::move(left));
}

// NotTest → "not" NotTest | Comparison
PythonParser::AstPtr PythonParser::parseNotTest(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "NotTest");
    if (node == nullptr)
        return nullptr;
    if (at("not")) {
        AstPtr unary = makeNode(AstKind::Unary, current());
        unary->op = "!";
        consume(*node);
        adopt(*unary, parseNotTest(*node));
        return unary;
    }
    return parseComparison(*node);
}

// Comparison → ArithExpr CompTail
PythonParser::AstPtr PythonParser::parseComparison(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Comparison");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseArithExpr(*node);
    return parseCompTail(*node, std::move(left), nullptr);
}

// CompTail → CompOp ArithExpr CompTail | ε
// Python chains comparisons: a < b < c means a < b and b < c, with b computed once. The AST
// repeats b, which is only correct because b has no side effect (it does not read input).
PythonParser::AstPtr PythonParser::parseCompTail(ParseTreeNode& parent, AstPtr left,
                                                 AstPtr previousRight)
{
    ParseTreeNode* node = openRule(parent, "CompTail");
    if (node == nullptr)
        return nullptr;
    if (!startsWith("CompOp")) {
        addEpsilon(*node);
        return left;
    }
    ParseTreeNode* opNode = openRule(*node, "CompOp");
    if (opNode == nullptr)
        return nullptr;
    const Token opToken = current();
    consume(*opNode);
    AstPtr right = parseArithExpr(*node);
    if (hasFailed())
        return nullptr;

    AstPtr comparison = makeNode(AstKind::Binary, opToken);
    comparison->op = opToken.lexeme;
    if (previousRight) {
        if (hasInput(*previousRight)) {
            reportError("A chained comparison would read input twice here: store the value in a "
                        "variable first", false);
            return nullptr;
        }
        comparison->children.push_back(std::move(previousRight));
    } else {
        comparison->children.push_back(std::move(left));
    }
    AstPtr rightCopy = right ? clone(*right) : nullptr;
    adopt(*comparison, std::move(right));

    AstPtr result;
    if (left) {
        // second and later comparisons of a chain: left holds the chain so far
        AstPtr both = makeNode(AstKind::Binary, opToken);
        both->op = "&&";
        both->children.push_back(std::move(left));
        both->children.push_back(std::move(comparison));
        result = std::move(both);
    } else {
        result = std::move(comparison);
    }
    if (!startsWith("CompOp")) {
        ParseTreeNode* end = openRule(*node, "CompTail");
        if (end != nullptr)
            addEpsilon(*end);
        return result;
    }
    // The next comparison starts from this one's right operand.
    AstPtr chain = std::move(result);
    ParseTreeNode* next = node;
    return parseCompTail(*next, std::move(chain), std::move(rightCopy));
}

// ArithExpr → Term ArithTail       ArithTail → ("+" | "-") Term ArithTail | ε
PythonParser::AstPtr PythonParser::parseArithExpr(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "ArithExpr");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseTerm(*node);
    return parseOperatorTail(*node, "ArithTail", {"+", "-"}, {"+", "-"}, &PythonParser::parseTerm,
                             std::move(left));
}

// Term → Factor TermTail      TermTail → ("*" | "/" | "//" | "%") Factor TermTail | ε
PythonParser::AstPtr PythonParser::parseTerm(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Term");
    if (node == nullptr)
        return nullptr;
    AstPtr left = parseFactor(*node);
    return parseOperatorTail(*node, "TermTail", {"*", "/", "//", "%"},
                             {"*", "real/", "floor/", "floor%"}, &PythonParser::parseFactor,
                             std::move(left));
}

PythonParser::AstPtr PythonParser::parseOperatorTail(ParseTreeNode& parent, const std::string& tailName,
                                                     const std::vector<std::string>& operators,
                                                     const std::vector<std::string>& astOperators,
                                                     SubParser parseOperand, AstPtr left)
{
    ParseTreeNode* node = openRule(parent, tailName);
    if (node == nullptr)
        return nullptr;
    if (at("**")) {
        reportError("The power operator ** is not part of Python (multiply instead)", false);
        return nullptr;
    }
    for (size_t i = 0; i < operators.size(); ++i) {
        if (!at(operators[i]))
            continue;
        AstPtr binary = makeNode(AstKind::Binary, current());
        binary->op = astOperators[i];
        consume(*node);
        AstPtr right = (this->*parseOperand)(*node);
        adopt(*binary, std::move(left));
        adopt(*binary, std::move(right));
        return parseOperatorTail(*node, tailName, operators, astOperators, parseOperand,
                                 std::move(binary));
    }
    addEpsilon(*node);
    return left;
}

// Factor → "-" Factor | "+" Factor | Atom
PythonParser::AstPtr PythonParser::parseFactor(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Factor");
    if (node == nullptr)
        return nullptr;
    if (at("-")) {
        AstPtr unary = makeNode(AstKind::Unary, current());
        unary->op = "-";
        consume(*node);
        adopt(*unary, parseFactor(*node));
        return unary;
    }
    if (at("+")) {
        consume(*node);   // +x is x
        return parseFactor(*node);
    }
    return parseAtom(*node);
}

// Atom → INT_LITERAL | FLOAT_LITERAL | STRING_LITERAL | "True" | "False" | IDENTIFIER
//      | "(" Expr ")" | Conversion "(" Expr ")" | "input" "(" ArgOpt ")"
// Conversion → "int" | "float" | "str"
PythonParser::AstPtr PythonParser::parseAtom(ParseTreeNode& parent)
{
    ParseTreeNode* node = openRule(parent, "Atom");
    if (node == nullptr)
        return nullptr;
    const Token token = current();
    if (at("(")) {
        consume(*node);
        AstPtr inner = parseExpr(*node);
        expect(")", *node, "')' to close the '(' on line " + std::to_string(token.line));
        return inner;
    }
    if (at("IDENTIFIER")) {
        consume(*node);
        if (at("(") && !hasFailed()) {
            reportError("Python does not know the function '" + token.lexeme + "' (it knows "
                        "print, input, int, float, str, range and exit)", false);
            return nullptr;
        }
        return variableNode(token);
    }
    if (startsWith("Conversion")) {
        ParseTreeNode* conversion = openRule(*node, "Conversion");
        if (conversion == nullptr)
            return nullptr;
        consume(*conversion);
        AstPtr cast = makeNode(AstKind::Cast, token);
        cast->dataType = token.lexeme == "int" ? "int" : token.lexeme == "float" ? "double" : "string";
        expect("(", *node, "'(' after '" + token.lexeme + "'");
        adopt(*cast, parseExpr(*node));
        expect(")", *node, "')' to close '" + token.lexeme + "('");
        return cast;
    }
    if (at("input")) {
        consume(*node);
        AstPtr input = makeNode(AstKind::InputLine, token);
        expect("(", *node, "'(' after 'input'");
        adopt(*input, parseArgOpt(*node));
        expect(")", *node, "')' to close 'input('");
        return input;
    }
    if (startsWith("Atom")) {
        AstPtr literal = makeNode(AstKind::Literal, token);
        literal->value = token.lexeme;
        if (at("INT_LITERAL"))
            literal->dataType = "int";
        else if (at("FLOAT_LITERAL"))
            literal->dataType = "double";   // a Python float is a 64-bit double
        else if (at("STRING_LITERAL"))
            literal->dataType = "string";
        else
            literal->dataType = "bool";
        consume(*node);
        return literal;
    }
    syntaxError("an expression");
    return nullptr;
}
