// Tests for the grammar (productions, FIRST sets) and the recursive-descent parser
// (AST shape, parse tree, syntax errors). Called from core_tests.cpp.

#include "core/parser/Grammar.h"
#include "core/parser/Parser.h"

#include <cctype>
#include <cstddef>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAILED (parser): " << what << "\n";
        ++failures;
    }
}

TokenType classifyWord(const std::string& word)
{
    static const std::set<std::string> keywords = {
        "int", "float", "double", "char", "bool", "string", "if", "else", "while", "for",
        "return", "cout", "cin", "endl", "true", "false", "using", "namespace", "std", "main"};
    const unsigned char first = static_cast<unsigned char>(word[0]);
    if (keywords.count(word))
        return TokenType::Keyword;
    if (first == '#')
        return TokenType::Directive;
    if (first == '"')
        return TokenType::StringLiteral;
    if (first == '\'')
        return TokenType::CharLiteral;
    if (std::isdigit(first))
        return word.find('.') == std::string::npos ? TokenType::IntLiteral : TokenType::FloatLiteral;
    if (std::isalpha(first) || first == '_')
        return TokenType::Identifier;
    if (first == '@')
        return TokenType::Error;
    if (word.size() == 1 && std::string("(){};,").find(word[0]) != std::string::npos)
        return TokenType::Separator;
    return TokenType::Operator;
}

// Where the word starting at `start` ends (one past its last character).
size_t wordEnd(const std::string& text, size_t start)
{
    size_t end = start + 1;
    if (text[start] == '"') {
        end = text.find('"', start + 1);
        return end == std::string::npos ? text.size() : end + 1;
    }
    if (text[start] == '#') {
        end = text.find('\n', start);
        return end == std::string::npos ? text.size() : end;
    }
    while (end < text.size() && text[end] != ' ' && text[end] != '\n')
        ++end;
    return end;
}

// A stand-in for the real lexer, so these tests do not depend on it: tokens are separated by
// spaces and '\n' starts a new line. A string literal runs to its closing quote and a
// directive to the end of the line, so both may contain spaces.
std::vector<Token> tokenize(const std::string& text)
{
    std::vector<Token> tokens;
    int line = 1;
    int column = 1;
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '\n' || text[i] == ' ') {
            line += text[i] == '\n' ? 1 : 0;
            column = text[i] == '\n' ? 1 : column + 1;
            ++i;
            continue;
        }
        const size_t end = wordEnd(text, i);
        const std::string word = text.substr(i, end - i);
        tokens.push_back({classifyWord(word), word, line, column});
        column += static_cast<int>(end - i);
        i = end;
    }
    tokens.push_back({TokenType::EndOfInput, "", line, column});
    return tokens;
}

struct Parsed {
    std::vector<Token> tokens;
    std::vector<Diagnostic> diagnostics;
    ParseResult result;
};

Parsed parseText(const std::string& text)
{
    Parsed parsed;
    parsed.tokens = tokenize(text);
    Parser parser(parsed.tokens);
    parsed.result = parser.parse(parsed.diagnostics);
    return parsed;
}

std::string inMain(const std::string& statements)
{
    return "int main ( ) { " + statements + " }";
}

// The first statement of main's body, or null.
const AstNode* firstStatement(const Parsed& parsed)
{
    if (!parsed.result.ast || !parsed.result.ast->child(0))
        return nullptr;
    return parsed.result.ast->child(0)->child(0);
}

// Prefix form of an expression tree, e.g. "(+ a (* b c))", to compare shapes in one string.
std::string prefixForm(const AstNode* node)
{
    if (!node)
        return "null";
    if (node->kind == AstKind::Variable)
        return node->name;
    if (node->kind == AstKind::Literal)
        return node->value;
    std::string text = "(" + node->op;
    for (const auto& child : node->children)
        text += " " + prefixForm(child.get());
    return text + ")";
}

std::string expressionShape(const std::string& expression)
{
    const Parsed parsed = parseText(inMain("x = " + expression + " ;"));
    const AstNode* assignment = firstStatement(parsed);
    return assignment ? prefixForm(assignment->child(0)) : "parse failed";
}

const char* const kSpecExample =
    "#include <iostream>\n"
    "using namespace std ;\n"
    "\n"
    "int main ( ) {\n"
    "    int count = 0 ;\n"
    "    float total = 0 ;\n"
    "    string name ;\n"
    "    cin >> name ;\n"
    "    for ( int i = 1 ; i <= 5 ; i ++ ) {\n"
    "        total += i * 1.5 ;\n"
    "        count ++ ;\n"
    "    }\n"
    "    if ( total > 10 && count == 5 ) {\n"
    "        cout << \"Hello \" << name << \", total = \" << total << endl ;\n"
    "    } else {\n"
    "        cout << \"small\" << endl ;\n"
    "    }\n"
    "    while ( count > 0 ) count -- ;\n"
    "    return 0 ;\n"
    "}\n";

void testSpecExample(int& failures)
{
    const Parsed parsed = parseText(kSpecExample);
    check(parsed.result.ok && parsed.diagnostics.empty(), "example program parses", failures);
    check(parsed.result.ast && parsed.result.ast->kind == AstKind::Program
              && parsed.result.ast->children.size() == 1,
          "Program has one Block child", failures);
    const AstNode* body = parsed.result.ast ? parsed.result.ast->child(0) : nullptr;
    const std::vector<AstKind> expected = {AstKind::VarDecl, AstKind::VarDecl, AstKind::VarDecl,
                                           AstKind::Read,    AstKind::For,     AstKind::If,
                                           AstKind::While,   AstKind::Return};
    bool kindsMatch = body && body->kind == AstKind::Block && body->children.size() == expected.size();
    for (size_t i = 0; kindsMatch && i < expected.size(); ++i)
        kindsMatch = body->child(i)->kind == expected[i];
    check(kindsMatch, "main's body has the 8 statements of the example in order", failures);
    check(body && body->child(4) && body->child(4)->line == 9, "for statement is on line 9", failures);

    const AstNode* print = body && body->child(5) ? body->child(5)->child(1)->child(0) : nullptr;
    check(print && print->kind == AstKind::Print && print->children.size() == 5
              && print->child(4)->kind == AstKind::Endl,
          "cout with four values and endl gives a Print with 5 children", failures);
}

void testPrecedenceAndAssociativity(int& failures)
{
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"a + b * c", "(+ a (* b c))"},
        {"a - b - c", "(- (- a b) c)"},
        {"a / b * c % d", "(% (* (/ a b) c) d)"},
        {"( a + b ) * c", "(* (+ a b) c)"},
        {"- a * ! b", "(* (- a) (! b))"},
        {"! ! a", "(! (! a))"},
        {"a - - b", "(- a (- b))"},
        {"a < b == c > d", "(== (< a b) (> c d))"},
        {"a || b && c == d < e + f", "(|| a (&& b (== c (< d (+ e f)))))"},
        {"a || b || c", "(|| (|| a b) c)"},
        {"( ( 7 ) )", "7"},
    };
    for (const auto& c : cases) {
        const std::string shape = expressionShape(c.first);
        check(shape == c.second, "shape of " + c.first + " is " + shape + ", expected " + c.second,
              failures);
    }
}

void testLiteralTypes(int& failures)
{
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"5", "int"}, {"2.5", "double"}, {"\"hi\"", "string"},
        {"'c'", "char"}, {"true", "bool"}, {"false", "bool"},
    };
    for (const auto& c : cases) {
        const Parsed parsed = parseText(inMain("x = " + c.first + " ;"));
        const AstNode* assignment = firstStatement(parsed);
        const AstNode* literal = assignment ? assignment->child(0) : nullptr;
        check(literal && literal->kind == AstKind::Literal && literal->value == c.first
                  && literal->dataType == c.second,
              "literal " + c.first + " has dataType " + c.second, failures);
    }
}

void testDanglingElse(int& failures)
{
    Parsed parsed = parseText(inMain("if ( a ) if ( b ) x = 1 ; else x = 2 ;"));
    const AstNode* outer = firstStatement(parsed);
    check(outer && outer->kind == AstKind::If && outer->children.size() == 2,
          "outer if has no else (else binds to the nearest if)", failures);
    const AstNode* inner = outer ? outer->child(1) : nullptr;
    check(inner && inner->kind == AstKind::If && inner->children.size() == 3,
          "inner if owns the else", failures);

    parsed = parseText(inMain("if ( a ) { if ( b ) x = 1 ; } else x = 2 ;"));
    outer = firstStatement(parsed);
    check(outer && outer->children.size() == 3 && outer->child(1)->kind == AstKind::Block,
          "braces make the else belong to the outer if", failures);
}

void testStatementShapes(int& failures)
{
    Parsed parsed = parseText(inMain("for ( int i = 0 ; i < 5 ; i ++ ) x += i ;"));
    const AstNode* loop = firstStatement(parsed);
    check(loop && loop->kind == AstKind::For && loop->children.size() == 4,
          "for has 4 children", failures);
    if (loop && loop->children.size() == 4) {
        check(loop->child(0)->kind == AstKind::VarDecl && loop->child(0)->name == "i"
                  && loop->child(0)->dataType == "int" && loop->child(0)->children.size() == 1,
              "for init is the declaration of i", failures);
        check(prefixForm(loop->child(1)) == "(< i 5)", "for condition is i < 5", failures);
        check(loop->child(2)->kind == AstKind::Assign && loop->child(2)->op == "++"
                  && loop->child(2)->children.empty(),
              "for update is i++ with no value child", failures);
        check(loop->child(3)->kind == AstKind::Assign && loop->child(3)->op == "+="
                  && loop->child(3)->children.size() == 1,
              "for body is x += i", failures);
    }

    parsed = parseText(inMain("for ( i = 0 ; i < 5 ; i += 2 ) { }"));
    loop = firstStatement(parsed);
    check(loop && loop->children.size() == 4 && loop->child(0)->kind == AstKind::Assign,
          "for init may be an assignment", failures);

    parsed = parseText(inMain("cin >> a >> b ;"));
    const AstNode* read = firstStatement(parsed);
    check(read && read->kind == AstKind::Read && read->children.size() == 2
              && read->child(0)->name == "a" && read->child(1)->name == "b",
          "cin >> a >> b reads two variables", failures);

    parsed = parseText(inMain("cout << \"a\" << x + 1 << endl ;"));
    const AstNode* print = firstStatement(parsed);
    check(print && print->children.size() == 3 && print->child(0)->kind == AstKind::Literal
              && print->child(1)->kind == AstKind::Binary && print->child(2)->kind == AstKind::Endl,
          "cout items become Print children in order", failures);

    parsed = parseText(inMain("int x ; double d = 1.5 ; while ( x ) { return 0 ; }"));
    const AstNode* body = parsed.result.ast ? parsed.result.ast->child(0) : nullptr;
    check(body && body->children.size() == 3 && body->child(0)->children.empty()
              && body->child(1)->children.size() == 1 && body->child(2)->kind == AstKind::While
              && body->child(2)->child(1)->kind == AstKind::Block
              && body->child(2)->child(1)->child(0)->kind == AstKind::Return,
          "declarations, while and nested block", failures);
}

void testAstToString(int& failures)
{
    const Parsed parsed = parseText(inMain("x = a + 1 ;"));
    if (!parsed.result.ast) {
        check(false, "astToString input parses", failures);
        return;
    }
    parsed.result.ast->child(0)->child(0)->child(0)->type = "int";
    const std::string expected = "Program\n"
                                 "  Block\n"
                                 "    Assign(x =)\n"
                                 "      Binary(+) : int\n"
                                 "        Variable(a)\n"
                                 "        Literal(int 1)\n";
    check(astToString(*parsed.result.ast) == expected, "astToString layout", failures);
    check(astKindToString(AstKind::VarDecl) == "VarDecl", "astKindToString", failures);
}

std::string grammarNameOf(const Token& token)
{
    switch (token.type) {
    case TokenType::Identifier:    return "IDENTIFIER";
    case TokenType::IntLiteral:    return "INT_LITERAL";
    case TokenType::FloatLiteral:  return "FLOAT_LITERAL";
    case TokenType::StringLiteral: return "STRING_LITERAL";
    case TokenType::CharLiteral:   return "CHAR_LITERAL";
    case TokenType::Directive:     return "DIRECTIVE";
    default:                       return token.lexeme;
    }
}

// Every interior node with its children must be a production of the grammar. Leaves are
// matched left to right with the tokens, so a leaf's terminal comes from its token's type.
void checkTreeNode(const ParseTreeNode& node, const std::vector<Token>& tokens, size_t& nextToken,
                   int& interiorNodes, int& failures)
{
    ++interiorNodes;
    std::vector<std::string> right;
    for (const auto& child : node.children) {
        if (!child->isTerminal) {
            right.push_back(child->label);
            checkTreeNode(*child, tokens, nextToken, interiorNodes, failures);
        } else if (child->label != "ε") {
            const bool inRange = nextToken < tokens.size();
            check(inRange && tokens[nextToken].lexeme == child->label,
                  "leaf '" + child->label + "' matches the next token", failures);
            right.push_back(inRange ? grammarNameOf(tokens[nextToken]) : "?");
            ++nextToken;
        }
    }
    check(Grammar::miniCpp().findProduction(node.label, right) >= 0,
          "parse tree node " + Production{node.label, right}.toString() + " is a production",
          failures);
}

void testParseTree(int& failures)
{
    const Parsed parsed = parseText(kSpecExample);
    const ParseTreeNode* root = parsed.result.parseTree.get();
    check(root && root->label == "Program" && !root->isTerminal, "parse tree root is Program", failures);
    if (!root)
        return;
    size_t nextToken = 0;
    int interiorNodes = 0;
    checkTreeNode(*root, parsed.tokens, nextToken, interiorNodes, failures);
    check(nextToken + 1 == parsed.tokens.size(), "parse tree leaves cover every token", failures);

}

void testGrammarData(int& failures)
{
    const Grammar& grammar = Grammar::miniCpp();
    const auto& first = grammar.firstSets();
    using Set = std::set<std::string>;

    check(grammar.startSymbol() == "Program", "the start symbol is Program", failures);
    check(grammar.productions().front().toString() == "Program → Header int main ( ) Block",
          "Production::toString", failures);
    check(grammar.findProduction("ElsePart", {}) >= 0
              && grammar.productions()[grammar.findProduction("ElsePart", {})].toString()
                     == "ElsePart → ε",
          "ε-production prints as ε", failures);
    check(grammar.findProduction("Stmt", {"Banana"}) == -1, "unknown production gives -1", failures);
    check(grammar.isNonTerminal("Stmt") && !grammar.isNonTerminal("IDENTIFIER"), "isNonTerminal",
          failures);

    check(first.at("Header") == Set{"DIRECTIVE", "using", "ε"}, "FIRST(Header)", failures);
    check(first.at("Expr") == Set{"!", "-", "(", "INT_LITERAL", "FLOAT_LITERAL", "STRING_LITERAL",
                                  "CHAR_LITERAL", "true", "false", "IDENTIFIER"},
          "FIRST(Expr)", failures);
    check(first.at("Stmt") == Set{"int", "float", "double", "char", "bool", "string", "IDENTIFIER",
                                  "if", "while", "for", "cout", "cin", "return", "{"},
          "FIRST(Stmt)", failures);
}

struct ErrorCase {
    std::vector<Token> tokens;
    int line;
    std::string message;   // exact message, or a part of it when `exact` is false
    bool exact;
};

// The parser may also add warnings (a missing #include, ...); these tests are about errors.
std::vector<Diagnostic> errorsOnly(const std::vector<Diagnostic>& diagnostics)
{
    std::vector<Diagnostic> errors;
    for (const Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.severity == Severity::Error)
            errors.push_back(diagnostic);
    }
    return errors;
}

void checkErrorCase(const ErrorCase& c, int& failures)
{
    std::vector<Diagnostic> all;
    Parser parser(c.tokens);
    const ParseResult result = parser.parse(all);
    const std::vector<Diagnostic> diagnostics = errorsOnly(all);
    const std::string what = "error '" + c.message + "'";
    check(!result.ok && !result.ast, what + ": parse fails", failures);
    check(result.parseTree && result.parseTree->label == "Program", what + ": partial tree kept",
          failures);
    check(diagnostics.size() == 1, what + ": exactly one diagnostic", failures);
    if (diagnostics.size() != 1)
        return;
    const Diagnostic& d = diagnostics.front();
    const bool textOk = c.exact ? d.message == c.message : d.message.find(c.message) != std::string::npos;
    check(textOk, what + ": message was '" + d.message + "'", failures);
    check(d.stage == Stage::Syntax && d.severity == Severity::Error, what + ": syntax error", failures);
    check(d.line == c.line, what + ": line " + std::to_string(d.line) + ", expected "
                                + std::to_string(c.line), failures);
}

void testSyntaxErrors(int& failures)
{
    const std::vector<ErrorCase> cases = {
        {tokenize("int main ( ) {\n int x = 5\n int y ;\n}"), 2,
         "Expected ';' after the declaration of 'x' but found 'int'", true},
        {tokenize("int main ( ) {\n if ( x > 1 {\n }\n}"), 2,
         "Expected ')' to close the condition of 'if' but found '{'", true},
        {tokenize("int main ( ) {\n x = ) ;\n}"), 2, "Expected an expression but found ')'", true},
        {tokenize("int main ( ) {\n\n else x = 1 ;\n}"), 3, "Expected a statement but found 'else'", true},
        {tokenize("int main ( ) {\n int x = @ ;\n}"), 2, "found the invalid text '@'", false},
        {tokenize("int main ( ) {\n int x ;\n"), 2,
         "Expected '}' to close the block opened on line 1 but found end of input", true},
        {tokenize("int main ( ) { }\n x"), 2, "but found 'x'", false},
        {tokenize("int main ( ) { x == 1 ; }"), 1, "Expected an assignment operator", false},
        {tokenize("int main ( ) { for ( int i = 0 ; i < 3 ) x = 1 ; }"), 1,
         "Expected ';' after the condition of the for loop but found ')'", true},
        {tokenize("int main ( ) { int = 5 ; }"), 1,
         "Expected a variable name after 'int' but found '='", true},
        {tokenize("#include <iostream>\nvoid main ( ) { }"), 2, "Expected 'int main()'", false},
        {tokenize("int main ( ) { cout x ; }"), 1, "Expected '<<' after 'cout' but found 'x'", true},
        {tokenize(""), 1, "but found end of input", false},
        {{}, 1, "but found end of input", false},
    };
    for (const ErrorCase& c : cases)
        checkErrorCase(c, failures);
}

// The parser must stop with at most one error on any input, never crash or loop.
void checkParsesCleanly(const std::vector<Token>& tokens, const std::string& what, int& failures)
{
    std::vector<Diagnostic> all;
    Parser parser(tokens);
    const ParseResult result = parser.parse(all);
    const std::vector<Diagnostic> diagnostics = errorsOnly(all);
    const bool consistent = result.ok ? (diagnostics.empty() && result.ast != nullptr)
                                      : (diagnostics.size() == 1 && !result.ast);
    check(consistent, what, failures);
}

void testRobustness(int& failures)
{
    // Delete each token of a valid program in turn.
    const std::vector<Token> example = tokenize(kSpecExample);
    for (size_t skip = 0; skip + 1 < example.size(); ++skip) {
        std::vector<Token> damaged = example;
        damaged.erase(damaged.begin() + static_cast<std::ptrdiff_t>(skip));
        checkParsesCleanly(damaged, "example without token " + std::to_string(skip), failures);
    }

    // Random token soup after a valid start, from a fixed linear congruential generator.
    const std::vector<std::string> pool = {
        "int", "x", "=", "5", ";", "(", ")", "{", "}", "if", "else", "while", "for", "cout", "<<",
        "cin", ">>", "endl", "return", "+", "-", "*", "!", "&&", "||", "==", "<", "2.5", "\"s\"",
        "'c'", "true", "++", "+=", "@", "#include <x>", "using", "namespace", "std", "main"};
    unsigned seed = 12345;
    for (int round = 0; round < 3000; ++round) {
        std::string text = round % 2 == 0 ? "int main ( ) { " : "";
        seed = seed * 1103515245u + 12345u;
        const unsigned length = (seed >> 16) % 25;
        for (unsigned k = 0; k < length; ++k) {
            seed = seed * 1103515245u + 12345u;
            const std::string& word = pool[(seed >> 16) % pool.size()];
            text += word + (word[0] == '#' ? "\n" : " ");   // a directive ends its line
        }
        checkParsesCleanly(tokenize(text), "random input: " + text, failures);
    }
}

} // namespace

int runParserTests()
{
    int failures = 0;
    testGrammarData(failures);
    testSpecExample(failures);
    testPrecedenceAndAssociativity(failures);
    testLiteralTypes(failures);
    testDanglingElse(failures);
    testStatementShapes(failures);
    testAstToString(failures);
    testParseTree(failures);
    testSyntaxErrors(failures);
    testRobustness(failures);
    return failures;
}
