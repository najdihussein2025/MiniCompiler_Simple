// Regression tests for the problems found in the independent review of the project: each test
// compiles a small program (or runs one algorithm) that used to go wrong. Called from
// core_tests.cpp; returns the number of failed checks.

#include "core/Compiler.h"
#include "core/lexer/Lexer.h"
#include "core/lexer/LexerDfa.h"
#include "core/parser/Grammar.h"
#include "core/parser/Parser.h"

#include <iostream>
#include <string>

namespace {

void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAIL [regression] " << what << "\n";
        ++failures;
    }
}

std::string program(const std::string& body)
{
    return "#include <iostream>\nusing namespace std;\nint main() {\n" + body + "\n}\n";
}

bool hasMessage(const CompileResult& result, Severity severity, const std::string& part)
{
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == severity && diagnostic.message.find(part) != std::string::npos)
            return true;
    }
    return false;
}

bool javaContains(const CompileResult& result, const std::string& part)
{
    return result.success && result.generatedCode.find(part) != std::string::npos;
}

// Brief 4.2: the tokens come from a selected automaton of the store.
void testSelectedLexer(int& failures)
{
    Compiler compiler;
    const CompileResult missing = compiler.compile(program("return 0;"), 7);
    check(hasMessage(missing, Severity::Error, "Automaton 7 cannot be used as the lexer"),
          "an unknown lexer ID is reported", failures);

    // IDs 1 to 4 hold the four built-in lexers, so the user's automata get the next free IDs.
    Automaton copy = compiler.lexerDfa();
    copy.id = compiler.store().nextFreeId();
    const int copyId = copy.id;
    compiler.store().insert(copy);
    check(compiler.compile(program("int x = 1; cout << x;"), copyId).success,
          "a copy of the lexer DFA stored under a new ID can tokenise", failures);

    // A DFA for (a|b)+ written as text, as automata were once typed into the store by hand.
    const std::string definition = "start q0\naccept q1\nq0 a q1\nq0 b q1\nq1 a q1\nq1 b q1\n";
    Automaton words;
    std::string error;
    parseAutomaton(definition, "", words, error);
    check(!Lexer::whyUnusable(words).empty(), "a DFA without a token class is refused", failures);
    parseAutomaton(definition, "Identifier", words, error);
    words.id = compiler.store().nextFreeId();
    compiler.store().insert(words);
    const CompileResult custom = compiler.compile("ab ba", words.id);
    check(custom.tokens.size() == 3 && custom.tokens[0].type == TokenType::Identifier &&
              custom.tokens[1].lexeme == "ba",
          "a user DFA labelled Identifier cuts 'ab ba' into two identifiers", failures);

    // The compiler keeps its own lexer: removing ID 1 from the store cannot break it.
    compiler.store().remove(LEXER_DFA_ID);
    check(compiler.compile(program("return 0;")).success, "compiling after removing ID 1", failures);
}

// << binds more tightly than comparisons and logical operators in C++.
void testOutputPrecedence(int& failures)
{
    Compiler compiler;
    const CompileResult loose = compiler.compile(program("int a = 0; int b = 7; cout << a || b;"));
    check(!loose.success && hasMessage(loose, Severity::Error, "binds more tightly than '||'"),
          "cout << a || b is a syntax error", failures);
    check(!compiler.compile(program("int a = 0; int b = 7; cout << a < b << endl;")).success,
          "cout << a < b is a syntax error", failures);
    check(compiler.compile(program("int a = 0; int b = 7; cout << (a || b) << a + b * 2;")).success,
          "parenthesised logic and arithmetic after << still work", failures);
}

void testLiterals(int& failures)
{
    Compiler compiler;
    const CompileResult escapes = compiler.compile(program("cout << \"bell\\a \\x41\\?\" << '\\v';"));
    check(javaContains(escapes, "\"bell\\007 A?\"") && javaContains(escapes, "'\\013'"),
          "C++-only escapes are rewritten for Java", failures);
    check(hasMessage(compiler.compile(program("cout << \"\\q\";")), Severity::Error,
                     "unknown escape sequence '\\q'"),
          "an unknown escape is an error", failures);
    check(hasMessage(compiler.compile(program("cout << \"\\x100\";")), Severity::Error,
                     "out of range"),
          "a hex escape above 255 is an error", failures);

    check(hasMessage(compiler.compile(program("int x = 08; cout << x;")), Severity::Error,
                     "Invalid digit '8' in the octal number 08"),
          "08 is an invalid octal number", failures);
    check(javaContains(compiler.compile(program("int x = 010; cout << x;")), "int x = 010;"),
          "010 stays octal", failures);

    const CompileResult strings = compiler.compile(program("string s = \"a\" + \"b\";"));
    check(hasMessage(strings, Severity::Error, "cannot join two string literals"),
          "\"a\" + \"b\" is an error", failures);
    check(compiler.compile(program("string s = \"a\"; s = s + \"b\" + \"c\"; cout << s;")).success,
          "s + \"b\" + \"c\" is fine", failures);
}

void testTranslation(int& failures)
{
    Compiler compiler;
    const CompileResult floats = compiler.compile(
        program("float f = -(-5.21); float g = -2.5; cout << f << g;"));
    check(javaContains(floats, "float f = (float) (-(-5.21));") &&
              javaContains(floats, "float g = -2.5f;"),
          "float initialisers from negated literals", failures);

    const CompileResult bools = compiler.compile(
        program("bool a = true; bool b = false; cout << (a < b) << (a == b);"));
    check(javaContains(bools, "(a ? 1 : 0) < (b ? 1 : 0)") && javaContains(bools, "a == b"),
          "booleans are ordered as numbers but compared with == directly", failures);

    const CompileResult modulo = compiler.compile(program("int n = 17; n %= 5; cout << n;"));
    check(javaContains(modulo, "n %= 5;"), "the %= operator", failures);
    check(hasMessage(compiler.compile(program("int n = 1; n %= 2.5; cout << n;")), Severity::Error,
                     "Operator '%=' needs integer operands"),
          "%= with a double is an error", failures);

    check(hasMessage(compiler.compile(program("char c = 200; cout << c;")), Severity::Warning,
                     "outside 0 to 127"),
          "a char constant above 127 is flagged", failures);
}

void testHeaderWarnings(int& failures)
{
    Compiler compiler;
    const CompileResult bare = compiler.compile("#define N 5\nint main() { cout << 1; }");
    check(bare.success, "a program without #include still compiles", failures);
    check(hasMessage(bare, Severity::Warning, "'#define N 5' is ignored"), "#define is flagged",
          failures);
    check(hasMessage(bare, Severity::Warning, "needs '#include <iostream>' and 'using namespace std;'"),
          "cout without its header is flagged", failures);
    check(compiler.compile(program("cout << 1;")).warningCount() == 0,
          "no warning with the usual header", failures);
}

// Deep programs give an error instead of overflowing the stack; long ones still compile.
void testLimits(int& failures)
{
    Compiler compiler;
    std::string nested(5000, '(');
    nested += "1" + std::string(5000, ')');
    check(hasMessage(compiler.compile(program("int x = " + nested + ";")), Severity::Error,
                     "too long or too deeply nested"),
          "5000 nested parentheses", failures);

    std::string statements;
    for (int i = 0; i < 1000; ++i)
        statements += "x++;\n";
    const CompileResult longProgram = compiler.compile(program("int x = 0;\n" + statements));
    check(longProgram.success, "a 1000-statement program compiles", failures);
}

// Every interior node of the parse tree knows which production of the grammar it applies.
bool allNodesHaveProductions(const ParseTreeNode& node)
{
    if (node.isTerminal)
        return true;
    if (node.production < 0)
        return false;
    for (const auto& child : node.children) {
        if (!allNodesHaveProductions(*child))
            return false;
    }
    return true;
}

void testRecordedProductions(int& failures)
{
    Compiler compiler;
    const CompileResult result = compiler.compile(program("int x = 1;\nif (x > 0) x = 2; else x--;"));
    check(result.parseTree != nullptr && result.parseTree->production == 0,
          "the root applies production 0 (Program → Header int main ( ) Block)", failures);
    check(result.parseTree != nullptr && allNodesHaveProductions(*result.parseTree),
          "every interior node names a production of the grammar", failures);
}

void testPositions(int& failures)
{
    Compiler compiler;
    const CompileResult utf8 = compiler.compile(program("int x = 1; cout << \"éé\" << x;"));
    const Token& x = utf8.tokens[utf8.tokens.size() - 4];   // then ; } and the end marker
    check(x.lexeme == "x" && x.column == 28, "columns count characters, not UTF-8 bytes (got " +
                                                 std::to_string(x.column) + ")", failures);

    const CompileResult undeclared = compiler.compile(program("int unused = 0;\n    total = 1;"));
    bool sorted = true;
    for (size_t i = 1; i < undeclared.diagnostics.size(); ++i)
        sorted = sorted && undeclared.diagnostics[i - 1].line <= undeclared.diagnostics[i].line;
    check(hasMessage(undeclared, Severity::Error, "'total' is not declared") && sorted,
          "semantic messages come in source order", failures);
    for (const Diagnostic& diagnostic : undeclared.diagnostics) {
        if (diagnostic.message.find("'total'") != std::string::npos)
            check(diagnostic.line == 5 && diagnostic.column == 5, "semantic errors have a column",
                  failures);
    }

    AutomatonStore store;
    Automaton automaton;
    for (int id : {4, 9, 2}) {
        automaton.id = id;
        store.insert(automaton);
    }
    check(store.indexOfId(9) == 1 && store.indexOfId(5) == -1, "indexOfId gives the slot", failures);
}

}  // namespace

int runRegressionTests()
{
    int failures = 0;
    testSelectedLexer(failures);
    testOutputPrecedence(failures);
    testLiterals(failures);
    testTranslation(failures);
    testHeaderWarnings(failures);
    testLimits(failures);
    testRecordedProductions(failures);
    testPositions(failures);
    return failures;
}
