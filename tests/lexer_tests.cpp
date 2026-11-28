// Unit tests for the lexical analysis stage: the lexer DFA itself and the maximal-munch lexer.
// runLexerTests() returns the number of failed checks and prints one line per failure.

#include "core/lexer/Lexer.h"
#include "core/lexer/LexerDfa.h"

#include <iostream>
#include <string>
#include <vector>

static void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAIL [lexer] " << what << "\n";
        ++failures;
    }
}

static const Automaton& lexerDfa()
{
    static const Automaton dfa = buildLexerDfa();
    return dfa;
}

static std::vector<Token> lex(const std::string& source, std::vector<Diagnostic>& diagnostics)
{
    const Lexer lexer(lexerDfa());
    return lexer.tokenize(source, diagnostics);
}

// Compact text form "Type(lexeme) Type(lexeme) ..." without the final EndOfInput,
// so a whole token sequence can be compared with one string.
static std::string describe(const std::vector<Token>& tokens)
{
    std::string text;
    for (const Token& token : tokens) {
        if (token.type == TokenType::EndOfInput)
            continue;
        if (!text.empty())
            text += ' ';
        text += tokenTypeToString(token.type) + "(" + token.lexeme + ")";
    }
    return text;
}

static void expectTokens(const std::string& source, const std::string& expected, int& failures)
{
    std::vector<Diagnostic> diagnostics;
    const std::string actual = describe(lex(source, diagnostics));
    check(actual == expected, "tokens of [" + source + "]\n    expected: " + expected +
                              "\n    actual:   " + actual, failures);
}

static bool hasPosition(const Token& token, int line, int column)
{
    return token.line == line && token.column == column;
}

static void testDfaShape(int& failures)
{
    const Automaton& dfa = lexerDfa();
    check(dfa.id == LEXER_DFA_ID, "lexer DFA has id LEXER_DFA_ID", failures);
    check(dfa.name == "C++ Lexer DFA", "lexer DFA name", failures);
    check(dfa.states.size() >= 25 && dfa.states.size() <= 40, "lexer DFA has 25..40 states", failures);

    const std::vector<std::string> knownTokens = {
        "Identifier", "IntLiteral", "FloatLiteral", "StringLiteral", "CharLiteral",
        "Operator", "Separator", "Directive", "Comment"};
    for (const State& state : dfa.states) {
        bool known = false;
        for (const std::string& name : knownTokens)
            known = known || state.acceptToken == name;
        check(state.isAccepting == known, "state '" + state.label + "' accepting <=> known acceptToken",
              failures);
    }
}

// Determinism: from every state, each of the 256 byte values may match at most one transition.
static void testDeterminism(int& failures)
{
    const Automaton& dfa = lexerDfa();
    for (const State& state : dfa.states) {
        const std::vector<Transition> outgoing = dfa.transitionsFrom(state.id);
        for (int code = 0; code < 256; ++code) {
            int matches = 0;
            for (const Transition& t : outgoing) {
                if (symbolMatches(t.symbol, static_cast<char>(code)))
                    ++matches;
            }
            check(matches <= 1, "state '" + state.label + "' is deterministic on byte " +
                                std::to_string(code), failures);
        }
    }
}

static void testSpecExampleBeginning(int& failures)
{
    const std::string source =
        "#include <iostream>\n"
        "using namespace std;\n"
        "\n"
        "int main() {\n"
        "    int count = 0;\n"
        "    float total = 0;\n"
        "    string name;\n"
        "    cin >> name;\n"
        "    for (int i = 1; i <= 5; i++) {\n"
        "        total += i * 1.5;\n";
    expectTokens(source,
        "Directive(#include <iostream>) Keyword(using) Keyword(namespace) Keyword(std) Separator(;) "
        "Keyword(int) Keyword(main) Separator(() Separator()) Separator({) "
        "Keyword(int) Identifier(count) Operator(=) IntLiteral(0) Separator(;) "
        "Keyword(float) Identifier(total) Operator(=) IntLiteral(0) Separator(;) "
        "Keyword(string) Identifier(name) Separator(;) "
        "Keyword(cin) Operator(>>) Identifier(name) Separator(;) "
        "Keyword(for) Separator(() Keyword(int) Identifier(i) Operator(=) IntLiteral(1) Separator(;) "
        "Identifier(i) Operator(<=) IntLiteral(5) Separator(;) Identifier(i) Operator(++) Separator()) "
        "Separator({) "
        "Identifier(total) Operator(+=) Identifier(i) Operator(*) FloatLiteral(1.5) Separator(;)",
        failures);

    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex(source, diagnostics);
    check(diagnostics.empty(), "example program: no lexical diagnostics", failures);
    check(tokens.size() > 11 && hasPosition(tokens[0], 1, 1), "example program: directive at 1:1", failures);
    check(tokens.size() > 11 && hasPosition(tokens[11], 5, 9), "example program: 'count' at 5:9", failures);
}

static void testSpecExampleEnd(int& failures)
{
    const std::string source =
        "    if (total > 10 && count == 5) {\n"
        "        cout << \"Hello \" << name << \", total = \" << total << endl;\n"
        "    } else {\n"
        "    while (count > 0) count--;\n"
        "    return 0;\n"
        "}\n";
    expectTokens(source,
        "Keyword(if) Separator(() Identifier(total) Operator(>) IntLiteral(10) Operator(&&) "
        "Identifier(count) Operator(==) IntLiteral(5) Separator()) Separator({) "
        "Keyword(cout) Operator(<<) StringLiteral(\"Hello \") Operator(<<) Identifier(name) "
        "Operator(<<) StringLiteral(\", total = \") Operator(<<) Identifier(total) Operator(<<) "
        "Keyword(endl) Separator(;) Separator(}) Keyword(else) Separator({) "
        "Keyword(while) Separator(() Identifier(count) Operator(>) IntLiteral(0) Separator()) "
        "Identifier(count) Operator(--) Separator(;) "
        "Keyword(return) IntLiteral(0) Separator(;) Separator(})",
        failures);

    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex(source, diagnostics);
    check(!tokens.empty() && tokens.back().type == TokenType::EndOfInput, "ends with EndOfInput", failures);
    check(!tokens.empty() && hasPosition(tokens.back(), 7, 1), "EndOfInput after the last newline", failures);
}

static void testMaximalMunch(int& failures)
{
    expectTokens("a<=b", "Identifier(a) Operator(<=) Identifier(b)", failures);
    expectTokens("a < = b", "Identifier(a) Operator(<) Operator(=) Identifier(b)", failures);
    expectTokens("cout<<x", "Keyword(cout) Operator(<<) Identifier(x)", failures);
    expectTokens("a+++b", "Identifier(a) Operator(++) Operator(+) Identifier(b)", failures);
    expectTokens("a>>=b", "Identifier(a) Operator(>>) Operator(=) Identifier(b)", failures);
    expectTokens("x!==y", "Identifier(x) Operator(!=) Operator(=) Identifier(y)", failures);
    expectTokens("a-=b--", "Identifier(a) Operator(-=) Identifier(b) Operator(--)", failures);
    expectTokens("a/=b/c%d", "Identifier(a) Operator(/=) Identifier(b) Operator(/) Identifier(c) "
                             "Operator(%) Identifier(d)", failures);
    expectTokens("p&&q||!r", "Identifier(p) Operator(&&) Identifier(q) Operator(||) Operator(!) "
                             "Identifier(r)", failures);
    expectTokens("3.14 42 0.5", "FloatLiteral(3.14) IntLiteral(42) FloatLiteral(0.5)", failures);
    expectTokens("12abc", "IntLiteral(12) Identifier(abc)", failures);
}

// "3." is not a float (a digit must follow the dot): maximal munch falls back to the last
// accepting state, giving IntLiteral 3, and the lone '.' is then an unexpected character.
static void testNumberEndingWithDot(int& failures)
{
    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex("3.", diagnostics);
    check(describe(tokens) == "IntLiteral(3) Error(.)", "\"3.\" gives IntLiteral then Error", failures);
    check(diagnostics.size() == 1 && diagnostics[0].message == "Unexpected character '.'" &&
          diagnostics[0].column == 2, "\"3.\" reports the '.' at column 2", failures);
}

static void testKeywordsAndIdentifiers(int& failures)
{
    expectTokens("int integer main mainly _x x1 true falsey",
        "Keyword(int) Identifier(integer) Keyword(main) Identifier(mainly) Identifier(_x) "
        "Identifier(x1) Keyword(true) Identifier(falsey)", failures);
    check(isKeyword("while") && isKeyword("endl") && isKeyword("std"), "isKeyword on keywords", failures);
    check(!isKeyword("While") && !isKeyword("x") && !isKeyword(""), "isKeyword on non-keywords", failures);
}

static void testCommentsAreSkipped(int& failures)
{
    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex("a // note\nb /* one\ntwo\n**/ c /**/ d/ e", diagnostics);
    check(describe(tokens) == "Identifier(a) Identifier(b) Identifier(c) Identifier(d) Operator(/) "
                              "Identifier(e)", "comments are dropped: " + describe(tokens), failures);
    check(diagnostics.empty(), "comments: no diagnostics", failures);
    check(tokens.size() == 7 && hasPosition(tokens[1], 2, 1), "comments: 'b' at 2:1", failures);
    check(tokens.size() == 7 && hasPosition(tokens[2], 4, 5), "comments: 'c' at 4:5 after block comment",
          failures);
    expectTokens("x = 1; // trailing comment", "Identifier(x) Operator(=) IntLiteral(1) Separator(;)",
                 failures);
}

static void testStringAndCharLiterals(int& failures)
{
    expectTokens("\"say \\\"hi\\\"\\n\"", "StringLiteral(\"say \\\"hi\\\"\\n\")", failures);
    expectTokens("\"\" \"a\\\\\"", "StringLiteral(\"\") StringLiteral(\"a\\\\\")", failures);
    expectTokens("\"// not a comment\"", "StringLiteral(\"// not a comment\")", failures);
    expectTokens("'a' '\\n' '\\'' ' '", "CharLiteral('a') CharLiteral('\\n') CharLiteral('\\'') "
                                        "CharLiteral(' ')", failures);
}

static void testUnterminatedLiterals(int& failures)
{
    std::vector<Diagnostic> diagnostics;
    std::vector<Token> tokens = lex("s = \"abc;\ny", diagnostics);
    check(describe(tokens) == "Identifier(s) Operator(=) Error(\"abc;) Identifier(y)",
          "unterminated string becomes one Error token: " + describe(tokens), failures);
    check(diagnostics.size() == 1 && diagnostics[0].message == "Unterminated string literal" &&
          diagnostics[0].line == 1 && diagnostics[0].column == 5 && diagnostics[0].stage == Stage::Lexical,
          "unterminated string diagnostic at 1:5", failures);
    check(tokens.size() == 5 && hasPosition(tokens[3], 2, 1), "lexing continues on the next line", failures);

    diagnostics.clear();
    tokens = lex("c = 'ab'; d = 'x", diagnostics);
    check(describe(tokens) == "Identifier(c) Operator(=) Error('ab') Separator(;) Identifier(d) "
                              "Operator(=) Error('x)", "bad char literals: " + describe(tokens), failures);
    check(diagnostics.size() == 2 && diagnostics[1].message == "Unterminated character literal",
          "unterminated char literal diagnostic", failures);

    diagnostics.clear();
    tokens = lex("a /* never\nclosed", diagnostics);
    check(describe(tokens) == "Identifier(a) Error(/* never\nclosed)", "unterminated block comment",
          failures);
    check(diagnostics.size() == 1 && diagnostics[0].message == "Unterminated block comment",
          "unterminated block comment diagnostic", failures);
    check(!tokens.empty() && hasPosition(tokens.back(), 2, 7), "EndOfInput after the bad comment", failures);
}

static void testUnexpectedCharacters(int& failures)
{
    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex("a @ b & c", diagnostics);
    check(describe(tokens) == "Identifier(a) Error(@) Identifier(b) Error(&) Identifier(c)",
          "unknown characters become Error tokens: " + describe(tokens), failures);
    check(diagnostics.size() == 2 && diagnostics[0].message == "Unexpected character '@'" &&
          diagnostics[0].line == 1 && diagnostics[0].column == 3, "'@' diagnostic at 1:3", failures);
    check(diagnostics.size() == 2 && diagnostics[1].message.find("'&&'") != std::string::npos,
          "single '&' suggests '&&'", failures);
}

static void testLineEndingsAndEmptyInput(int& failures)
{
    std::vector<Diagnostic> diagnostics;
    std::vector<Token> tokens = lex("#include <iostream>  \r\nint x;\r\n", diagnostics);
    check(describe(tokens) == "Directive(#include <iostream>) Keyword(int) Identifier(x) Separator(;)",
          "CRLF: directive lexeme is trimmed: " + describe(tokens), failures);
    check(tokens.size() == 5 && hasPosition(tokens[1], 2, 1) && hasPosition(tokens[2], 2, 5),
          "CRLF: positions on line 2", failures);
    check(diagnostics.empty(), "CRLF: no diagnostics", failures);

    tokens = lex("", diagnostics);
    check(tokens.size() == 1 && tokens[0].type == TokenType::EndOfInput && hasPosition(tokens[0], 1, 1),
          "empty input gives only EndOfInput at 1:1", failures);
    tokens = lex("  \n\t", diagnostics);
    check(tokens.size() == 1 && hasPosition(tokens[0], 2, 2), "whitespace-only input", failures);
}

int runLexerTests()
{
    int failures = 0;
    testDfaShape(failures);
    testDeterminism(failures);
    testSpecExampleBeginning(failures);
    testSpecExampleEnd(failures);
    testMaximalMunch(failures);
    testNumberEndingWithDot(failures);
    testKeywordsAndIdentifiers(failures);
    testCommentsAreSkipped(failures);
    testStringAndCharLiterals(failures);
    testUnterminatedLiterals(failures);
    testUnexpectedCharacters(failures);
    testLineEndingsAndEmptyInput(failures);
    return failures;
}
