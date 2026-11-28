// Unit tests for the multi-language part of the compiler: the lexer DFAs of Java, C#
// and Python, Python's indentation pass, the four grammars, the three new parsers, the
// language-specific semantic rules, the code generators, and the sample programs written in
// each language (valid ones must translate into every other language, invalid ones must stop
// with the expected first error).
// runLanguageTests() returns the number of failed checks and prints one line per failure.

#include "core/Compiler.h"
#include "core/Frontend.h"
#include "core/lexer/Lexer.h"
#include "core/lexer/LexerDfa.h"
#include "core/parser/Grammar.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifndef SAMPLES_DIR
#define SAMPLES_DIR "tests/samples"
#endif

namespace fs = std::filesystem;

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::cout << "FAIL [language] " << what << "\n";
        ++failures;
    }
}

std::string describeTokens(const std::vector<Token>& tokens)
{
    std::string text;
    for (const Token& token : tokens) {
        if (token.type == TokenType::EndOfInput)
            continue;
        if (!text.empty())
            text += ' ';
        text += tokenTypeToString(token.type);
        if (!token.lexeme.empty())
            text += "(" + token.lexeme + ")";
    }
    return text;
}

std::vector<Token> lex(Language language, const std::string& source, std::vector<Diagnostic>& diagnostics)
{
    return tokenizeSource(language, buildLexerDfa(language), source, diagnostics);
}

std::string lexText(Language language, const std::string& source)
{
    std::vector<Diagnostic> diagnostics;
    return describeTokens(lex(language, source, diagnostics));
}

bool hasMessage(const CompileResult& result, Stage stage, const std::string& piece)
{
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.stage == stage && diagnostic.severity == Severity::Error &&
            diagnostic.message.find(piece) != std::string::npos)
            return true;
    }
    return false;
}

std::string firstError(const CompileResult& result)
{
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == Severity::Error)
            return stageToString(diagnostic.stage) + " " + std::to_string(diagnostic.line) + ": " +
                   diagnostic.message;
    }
    return "(no error)";
}

std::string astOf(const CompileResult& result)
{
    return result.ast ? astToString(*result.ast) : "";
}

const Compiler& compiler()
{
    static const Compiler instance;
    return instance;
}

CompileResult compile(Language from, const std::string& source, Language to = Language::Cpp)
{
    if (from == to)
        to = from == Language::Cpp ? Language::Java : Language::Cpp;
    return compiler().compile(source, from, to);
}

// ---------------------------------------------------------------- lexical analysis

void testLexerDfas()
{
    for (Language language : allLanguages()) {
        const Automaton dfa = buildLexerDfa(language);
        const std::string name = languageName(language);
        check(dfa.id == lexerDfaIdFor(language) && dfa.language == name,
              name + " lexer DFA has its own ID and language");
        int ambiguous = 0;
        for (const State& state : dfa.states) {
            for (int code = 0; code < 256; ++code) {
                int moves = 0;
                for (const Transition& t : dfa.transitionsFrom(state.id)) {
                    if (symbolMatches(t.symbol, static_cast<char>(code)))
                        ++moves;
                }
                if (moves > 1)
                    ++ambiguous;
            }
        }
        check(ambiguous == 0, name + " lexer DFA is deterministic (every state x 256 bytes)");
        check(Lexer::whyUnusable(dfa).empty(), name + " lexer DFA can drive the lexer");
    }
    check(buildLexerDfa(Language::Cpp).states.size() == 30, "the C++ DFA still has 30 states");
    check(compiler().store().size() == 4, "the four lexer DFAs are stored (IDs 1 to 4)");
}

void testJavaAndCSharpTokens()
{
    check(lexText(Language::Java, "float f = 2.5f;") ==
              "Keyword(float) Identifier(f) Operator(=) FloatLiteral(2.5f) Separator(;)",
          "Java: 2.5f is one float literal");
    check(lexText(Language::Java, "boolean ok; String s; int main;") ==
              "Keyword(boolean) Identifier(ok) Separator(;) Keyword(String) Identifier(s) "
              "Separator(;) Keyword(int) Identifier(main) Separator(;)",
          "Java: boolean and String are keywords, main is an identifier");
    check(lexText(Language::Java, "System.out.println(x[0]);") ==
              "Keyword(System) Separator(.) Identifier(out) Separator(.) Identifier(println) "
              "Separator(() Identifier(x) Separator([) IntLiteral(0) Separator(]) Separator()) "
              "Separator(;)",
          "Java: '.', '[' and ']' are separators");
    check(lexText(Language::CSharp, "int.Parse(Console.ReadLine());") ==
              "Keyword(int) Separator(.) Identifier(Parse) Separator(() Keyword(Console) "
              "Separator(.) Identifier(ReadLine) Separator(() Separator()) Separator()) Separator(;)",
          "C#: int.Parse(Console.ReadLine())");
    check(lexText(Language::Cpp, "boolean String") == "Identifier(boolean) Identifier(String)",
          "C++: boolean and String are ordinary identifiers");

    std::vector<Diagnostic> diagnostics;
    lex(Language::CSharp, "x = $\"a\";", diagnostics);
    check(diagnostics.size() == 1 && diagnostics[0].message.find("interpolated") != std::string::npos,
          "C#: $ is refused with a hint about interpolated strings");
}

void testPythonTokens()
{
    check(lexText(Language::Python, "s = 'it' + \"is\"  # comment") ==
              "Identifier(s) Operator(=) StringLiteral('it') Operator(+) StringLiteral(\"is\") Newline",
          "Python: both quotes make strings, # starts a comment, NEWLINE ends the line");
    check(lexText(Language::Python, "a // b //= c ** d != e") ==
              "Identifier(a) Operator(//) Identifier(b) Operator(//=) Identifier(c) Operator(**) "
              "Identifier(d) Operator(!=) Identifier(e) Newline",
          "Python: // //= ** and != are operators");
    check(lexText(Language::Python, "if not x and y or True: pass") ==
              "Keyword(if) Keyword(not) Identifier(x) Keyword(and) Identifier(y) Keyword(or) "
              "Keyword(True) Separator(:) Keyword(pass) Newline",
          "Python: and, or, not, True and pass are keywords");

    std::vector<Diagnostic> diagnostics;
    lex(Language::Python, "x = !y", diagnostics);
    check(diagnostics.size() == 1 && diagnostics[0].message.find("not") != std::string::npos,
          "Python: '!' alone is refused with a hint to write 'not'");
    diagnostics.clear();
    lex(Language::Python, "x = 'open", diagnostics);
    check(diagnostics.size() == 1 && diagnostics[0].message == "Unterminated string literal",
          "Python: an unclosed '...' is an unterminated string, not a char");
}

void testPythonIndentation()
{
    const std::string program = "if a:\n    b = 1\n    if c:\n        d = 2\ne = 3\n";
    check(lexText(Language::Python, program) ==
              "Keyword(if) Identifier(a) Separator(:) Newline Indent Identifier(b) Operator(=) "
              "IntLiteral(1) Newline Keyword(if) Identifier(c) Separator(:) Newline Indent "
              "Identifier(d) Operator(=) IntLiteral(2) Newline Dedent Dedent Identifier(e) "
              "Operator(=) IntLiteral(3) Newline",
          "Python: INDENT and DEDENT follow the indentation, two DEDENTs close two blocks");

    check(lexText(Language::Python, "x = (1 +\n     2)\n\n# only a comment\ny = x\n") ==
              "Identifier(x) Operator(=) Separator(() IntLiteral(1) Operator(+) IntLiteral(2) "
              "Separator()) Newline Identifier(y) Operator(=) Identifier(x) Newline",
          "Python: no NEWLINE inside parentheses; blank and comment lines are skipped");

    std::vector<Diagnostic> diagnostics;
    const std::vector<Token> tokens = lex(Language::Python, "if a:\n    b = 1\n", diagnostics);
    check(tokens.size() >= 6 && tokens[5].line == 2 && tokens[5].column == 5,
          "Python: 'b' is at line 2, column 5");
    check(lexText(Language::Python, "if a:\n    b = 1").find("Dedent") != std::string::npos,
          "Python: blocks still open at the end of the file are closed");

    diagnostics.clear();
    lex(Language::Python, "if a:\n\tb = 1\n", diagnostics);
    check(!diagnostics.empty() && diagnostics[0].message.find("tabs") != std::string::npos,
          "Python: a tab in the indentation is refused");
    diagnostics.clear();
    lex(Language::Python, "if a:\n        b = 1\n    c = 2\n", diagnostics);
    check(!diagnostics.empty() && diagnostics[0].message.find("does not match") != std::string::npos,
          "Python: a dedent to an unknown column is refused");
}

void testLexerSelection()
{
    const CompileResult wrong = compiler().compile("x = 1\nprint(x)\n", Language::Python,
                                                   Language::Java, lexerDfaIdFor(Language::Java));
    check(hasMessage(wrong, Stage::Lexical, "lexer of Java") &&
              hasMessage(wrong, Stage::Lexical, "Python"),
          "the Java lexer is refused for a Python program, with an explanation");
    const CompileResult right = compiler().compile("x = 1\nprint(x)\n", Language::Python,
                                                   Language::Java, lexerDfaIdFor(Language::Python));
    check(right.success && right.lexerId == 4, "the Python lexer (ID 4) tokenises Python");
}

// ---------------------------------------------------------------- grammars and parsing

void testGrammars()
{
    check(Grammar::forLanguage(Language::Cpp).productions().size() == 89,
          "the C++ grammar still has 89 productions");
}

// Every parse succeeds only if each tree node matches a production (ParserBase::parse checks),
// and the leaves of the parse tree, read from left to right, must be the program's tokens.
void collectLeaves(const ParseTreeNode& node, std::string& text)
{
    if (node.isTerminal) {
        if (node.label == "ε")
            return;
        if (!text.empty())
            text += ' ';
        text += node.label;
        return;
    }
    for (const auto& child : node.children)
        collectLeaves(*child, text);
}

void checkParseTree(Language language, const std::string& source)
{
    const CompileResult result = compile(language, source);
    const std::string name = languageName(language);
    check(result.parseTree && result.parseTree->label == "Program" && result.ast,
          name + ": the program parses, the tree root is Program");
    if (!result.parseTree)
        return;
    std::string terminals;
    for (const Token& token : result.tokens) {
        if (token.type == TokenType::EndOfInput)
            continue;
        if (!terminals.empty())
            terminals += ' ';
        const bool layout = token.type == TokenType::Newline || token.type == TokenType::Indent ||
                            token.type == TokenType::Dedent;
        terminals += layout ? tokenTypeToString(token.type) == "Newline" ? "NEWLINE"
                              : tokenTypeToString(token.type) == "Indent" ? "INDENT" : "DEDENT"
                            : token.lexeme;
    }
    std::string leaves;
    collectLeaves(*result.parseTree, leaves);
    check(leaves == terminals, name + ": the tree leaves are the program's tokens (got " + leaves + ")");
}

void testParsers()
{
    checkParseTree(Language::Java, "public class A { public static void main(String[] a) { "
                                    "int x = 1; if (x > 0) System.out.println(x); } }");
    checkParseTree(Language::CSharp, "using System; class P { static void Main() { "
                                      "int x = (int) 2.5; Console.WriteLine(x); } }");
    checkParseTree(Language::Python, "x = 1\nif x > 0:\n    print(x)\nelse:\n    pass\n");

    // Python precedence: not binds more loosely than ==; C-family ! binds tightly.
    const CompileResult notEq = compile(Language::Python, "a = True\nb = not a == False\nprint(b)\n");
    check(astOf(notEq).find("Unary(!) : bool\n        Binary(==)") != std::string::npos,
          "Python: not a == b is not (a == b)");

    const CompileResult chain = compile(Language::Python, "x = 5\nok = 1 < x < 10\nprint(ok)\n");
    check(astOf(chain).find("Binary(&&)") != std::string::npos &&
              astOf(chain).find("Binary(<)") != astOf(chain).rfind("Binary(<)"),
          "Python: 1 < x < 10 becomes 1 < x and x < 10");

    const CompileResult csharpCasts = compile(Language::CSharp,
        "using System; class P { static void Main() { int a = (int) 2.5; int b = (int.Parse(\"3\")); "
        "Console.WriteLine(a + b); } }");
    check(csharpCasts.success && astOf(csharpCasts).find("Cast(int) : int\n        Literal(double 2.5)") !=
                                     std::string::npos,
          "C#: (int) 2.5 is a cast and (int.Parse(\"3\")) an expression (two-token lookahead)");

    const CompileResult compound = compile(Language::Python, "x = 7\nx //= 2\nprint(x)\n");
    check(astOf(compound).find("Assign(x =)") != std::string::npos &&
              astOf(compound).find("Binary(floor/)") != std::string::npos,
          "Python: x //= 2 is x = x // 2 (floor division)");

    const CompileResult range = compile(Language::Python, "for i in range(5):\n    print(i)\n");
    check(astOf(range).find("ForRange(i)\n      Literal(int 0)") != std::string::npos,
          "Python: range(5) starts at 0 with step 1");

    check(hasMessage(compile(Language::Python, "x = 2 ** 3\n"), Stage::Syntax, "power operator"),
          "Python: ** is refused with an explanation");
    check(hasMessage(compile(Language::Python, "x = len(\"ab\")\n"), Stage::Syntax,
                     "does not know the function 'len'"),
          "Python: an unknown function is named in the error");
    check(hasMessage(compile(Language::Python, "x = 1\n    y = 2\n"), Stage::Syntax, "indented"),
          "Python: an unexpected indent is a syntax error");
    check(hasMessage(compile(Language::Java, "public class A { public static void start(String[] a) {} }"),
                     Stage::Syntax, "must be called 'main'"),
          "Java: the method must be called main");
    check(hasMessage(compile(Language::Java, "public class A { public static void main(String[] a) { "
                                             "System.out.printf(1); } }"),
                     Stage::Syntax, "System.out.println or System.out.print"),
          "Java: only print and println are known");
    check(hasMessage(compile(Language::CSharp, "class P { static int Main() { return; } }"),
                     Stage::Syntax, "must return a value"),
          "C#: int Main must return an exit code");
}

// ---------------------------------------------------------------- semantic analysis

std::string javaProgram(const std::string& body)
{
    return "public class Main { public static void main(String[] args) { " + body + " } }";
}

std::string csharpProgram(const std::string& body)
{
    return "using System; class Program { static void Main() { " + body + " } }";
}

void testJavaSemantics()
{
    check(hasMessage(compile(Language::Java, javaProgram("int n = 1; while (n) { n--; }")),
                     Stage::Semantic, "must be a boolean"),
          "Java: an int condition is refused");
    check(hasMessage(compile(Language::Java, javaProgram("boolean b = !5;")), Stage::Semantic,
                     "needs a boolean"),
          "Java: ! needs a boolean");
    check(hasMessage(compile(Language::Java, javaProgram("String s = \"a\"; boolean b = s == \"a\";")),
                     Stage::Semantic, "a.equals(b)"),
          "Java: == on Strings is refused (it compares references)");
    check(compile(Language::Java, javaProgram("String s = \"a\"; boolean b = s.equals(\"a\"); "
                                               "System.out.println(b);")).success,
          "Java: equals() compares text");
    check(compile(Language::Java, javaProgram("char c = 65; System.out.println(c);")).success,
          "Java: an int constant that fits goes into a char");
    check(hasMessage(compile(Language::Java, javaProgram("int i = 65; char c = i;")),
                     Stage::Semantic, "without a cast"),
          "Java: an int variable needs a cast to become a char");
    check(hasMessage(compile(Language::Java, javaProgram("int x = 1; { int x = 2; }")),
                     Stage::Semantic, "does not let a variable hide another one"),
          "Java: an inner variable cannot hide an outer one");
    check(compile(Language::Java, javaProgram("{ int x = 1; System.out.println(x); } "
                                               "int x = 2; System.out.println(x);")).success,
          "Java: { int x; } int x; is allowed (unlike C#)");
    check(compile(Language::Java, javaProgram("String s = \"n=\" + 3 + 'c' + true + 2.5; "
                                               "System.out.println(s);")).success,
          "Java: + joins text with any value");
    check(hasMessage(compile(Language::Java, javaProgram("int x = (int) true;")), Stage::Semantic,
                     "Cannot convert a boolean"),
          "Java: a boolean cannot be cast to int");
    check(hasMessage(compile(Language::Java, javaProgram("System.exit(1.5);")), Stage::Semantic,
                     "exit code must be an int"),
          "Java: System.exit needs an int");
}

void testCSharpSemantics()
{
    check(hasMessage(compile(Language::CSharp, csharpProgram("char c = 'a'; c += 1;")),
                     Stage::Semantic, "C# cannot add"),
          "C#: char += int is refused (C# needs a cast)");
    check(compile(Language::CSharp, csharpProgram("char c = 'a'; c++; Console.WriteLine(c);")).success,
          "C#: c++ on a char is fine");
    check(hasMessage(compile(Language::CSharp, csharpProgram("int n = Convert.ToInt32(2.5);")),
                     Stage::Semantic, "rounds"),
          "C#: Convert.ToInt32 of a double is refused (it rounds to even)");
    check(compile(Language::CSharp, csharpProgram("string s = \"a\"; if (s == \"a\") { "
                                                   "Console.WriteLine(s); }")).success,
          "C#: == compares string text");
    check(hasMessage(compile(Language::CSharp, csharpProgram("string a = \"x\"; bool b = a < \"y\";")),
                     Stage::Semantic, "only be compared with == and !="),
          "C#: < on strings is refused");
    check(hasMessage(compile(Language::CSharp, csharpProgram("int n = int.Parse(5);")), Stage::Semantic,
                     "needs a string"),
          "C#: int.Parse needs a string");
    check(hasMessage(compile(Language::CSharp, csharpProgram("bool done = 1;")), Stage::Semantic,
                     "Cannot assign an int"),
          "C#: an int is not a bool");
}

void testPythonSemantics()
{
    const CompileResult declared = compile(Language::Python, "x = 1\nif x > 0:\n    y = 2.5\nprint(y)\n");
    check(declared.success && astOf(declared).find("VarDecl(double y)") <
                                  astOf(declared).find("VarDecl(int x)"),
          "Python: a variable first assigned in a block is declared at the top (hoisted)");
    check(astOf(declared).find("VarDecl(int x) : ") == std::string::npos &&
              astOf(declared).find("VarDecl(int x)") != std::string::npos,
          "Python: a top-level first assignment becomes the declaration");
    check(hasMessage(compile(Language::Python, "x = 1.5\nx = 2\n"), Stage::Semantic, "2.0"),
          "Python: changing a float variable to an int is refused, with a hint");
    check(compile(Language::Python, "n = 3\nwhile n:\n    n -= 1\ns = \"\"\nif not s:\n    print(n)\n").success,
          "Python: numbers and strings are true or false in conditions");
    check(compile(Language::Python, "a = 1\nb = 0\nif a and b:\n    print(a)\n").success,
          "Python: and between numbers is fine in a condition");
    check(hasMessage(compile(Language::Python, "a = 1\nb = a and 2\n"), Stage::Semantic,
                     "gives one of the two values"),
          "Python: and between numbers outside a condition is refused");
    check(hasMessage(compile(Language::Python, "n = 2\nfor i in range(0, 10, n):\n    print(i)\n"),
                     Stage::Semantic, "must be a constant"),
          "Python: the step of range() must be a constant");
    check(hasMessage(compile(Language::Python, "x = 7.5 % 2\n"), Stage::Semantic, "needs int operands"),
          "Python: % is kept to integers");
    check(compile(Language::Python, "x = 7 / 2\ny = 7 // 2\nz = 7.5 // 2\nprint(x, y, z)\n").success &&
              astOf(compile(Language::Python, "x = 7 / 2\n")).find("Binary(real/) : double") != std::string::npos,
          "Python: / always gives a float");
    check(hasMessage(compile(Language::Python, "x = 010\n"), Stage::Semantic, "leading zeros"),
          "Python: 010 is refused (as in Python 3)");
    check(compile(Language::Python, "a = \"apple\" < \"banana\"\nprint(a)\n").success,
          "Python: strings are ordered alphabetically");
}

// ---------------------------------------------------------------- code generation

void testGenerators()
{
    const auto code = [](Language from, const std::string& source, Language to) {
        return compiler().compile(source, from, to).generatedCode;
    };
    const std::string cppDivision = "int main() { int a = -7; int b = 2; cout << a / b << a % b; return 0; }";
    const std::string python = code(Language::Cpp, cppDivision, Language::Python);
    check(python.find("_div(a, b)") != std::string::npos && python.find("_mod(a, b)") != std::string::npos,
          "C++ -> Python: integer / and % keep C's rounding (helpers _div, _mod)");

    const std::string floorDivision = "a = -7\nb = 2\nprint(a // b, a % b, a / b)\n";
    check(code(Language::Python, floorDivision, Language::Java).find("Math.floorDiv(a, b)") != std::string::npos,
          "Python -> Java: // becomes Math.floorDiv");
    check(code(Language::Python, floorDivision, Language::CSharp).find("FloorMod(a, b)") != std::string::npos,
          "Python -> C#: % becomes FloorMod");
    check(code(Language::Python, floorDivision, Language::Cpp).find("static_cast<double>(a) / b") != std::string::npos,
          "Python -> C++: / of two ints divides as reals");

    const std::string chars = "int main() { char c = 'a'; c = c + 1; int n = c; cout << c << n; return 0; }";
    const std::string pythonChars = code(Language::Cpp, chars, Language::Python);
    check(pythonChars.find("chr(ord(c) + 1)") != std::string::npos && pythonChars.find("n = ord(c)") != std::string::npos,
          "C++ -> Python: a char is a one-letter string, with ord() and chr()");

    const std::string csharp = code(Language::Java, javaProgram("System.out.println(2.5 + \" \" + true);"),
                                    Language::CSharp);
    check(csharp.find("CultureInfo.InvariantCulture") != std::string::npos &&
              csharp.find("FormatNumber(2.5)") != std::string::npos &&
              csharp.find("? \"true\" : \"false\"") != std::string::npos,
          "Java -> C#: invariant culture, Java's way of printing doubles and booleans");

    const std::string shadow = "int main() { int x = 1; { int x = 2; cout << x; } cout << x; return 0; }";
    check(code(Language::Cpp, shadow, Language::Java).find("int x_2 = 2;") != std::string::npos,
          "C++ -> Java: an inner variable that hides an outer one is renamed");
    check(code(Language::Cpp, shadow, Language::Python).find("x_2 = 2") != std::string::npos,
          "C++ -> Python: the same renaming (Python has no block scope)");

    const CompileResult same = compiler().compile("x = 1\n", Language::Python, Language::Python);
    check(!same.success && hasMessage(same, Stage::Translation, "choose a different target"),
          "translating a language into itself is refused");
}

// ---------------------------------------------------------------- the sample programs

std::string readFile(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    std::string text = buffer.str();
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

void testSamples(Language language, const std::string& folder, const std::string& extension)
{
    const fs::path directory = fs::path(SAMPLES_DIR) / folder;
    int valid = 0;
    int invalid = 0;
    if (!fs::exists(directory)) {
        check(false, "the samples folder " + directory.string() + " exists");
        return;
    }
    for (const auto& entry : fs::directory_iterator(directory)) {
        const fs::path path = entry.path();
        if (path.extension() != extension)
            continue;
        const std::string name = path.filename().string();
        const std::string source = readFile(path);
        if (name[0] >= '0' && name[0] <= '9') {
            ++valid;
            for (Language target : allLanguages()) {
                if (target == language)
                    continue;
                const CompileResult result = compiler().compile(source, language, target);
                check(result.success && !result.generatedCode.empty(),
                      name + " translates to " + targetName(target) + " (" + firstError(result) + ")");
            }
        } else if (name[0] == 'e') {
            ++invalid;
            std::istringstream expected(readFile(path.parent_path() / (path.stem().string() + ".expected.txt")));
            std::string stage, line, piece;
            std::getline(expected, stage);
            std::getline(expected, line);
            std::getline(expected, piece);
            const CompileResult result = compile(language, source);
            const std::string error = firstError(result);
            check(!result.success && error.rfind(stage + " " + line + ": ", 0) == 0 &&
                      error.find(piece) != std::string::npos,
                  name + " stops with \"" + stage + " " + line + ": ..." + piece + "\" (got \"" + error + "\")");
        }
    }
    check(valid >= 5 && invalid >= 4, languageName(language) + " has its sample programs");
}

} // namespace

int runLanguageTests()
{
    failures = 0;
    testLexerDfas();
    testJavaAndCSharpTokens();
    testPythonTokens();
    testPythonIndentation();
    testLexerSelection();
    testGrammars();
    testParsers();
    testJavaSemantics();
    testCSharpSemantics();
    testPythonSemantics();
    testGenerators();
    testSamples(Language::Java, "java", ".java");
    testSamples(Language::CSharp, "csharp", ".cs");
    testSamples(Language::Python, "python", ".py");
    return failures;
}
