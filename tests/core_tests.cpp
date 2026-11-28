// Test driver: runs every unit-test suite, then the end-to-end tests that push each program
// in tests/samples through the whole compiler. No framework: each check prints one line when
// it fails, and the program exits with a non-zero code when anything failed.
//
// Sample conventions (tests/samples):
//   NN_name.cpp + NN_name.expected.java   a valid program and the exact Java we must produce
//   eN_name.cpp + eN_name.expected.txt    an invalid program; the .txt holds three lines:
//                                         stage, line, and a piece of the first error message

#include "core/Compiler.h"
#include "core/lexer/LexerDfa.h"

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

int runAutomataTests();
int runLexerTests();
int runParserTests();
int runSemanticTests();
int runCodegenTests();
int runRegressionTests();
int runLanguageTests();
int runExplanationTests();

namespace fs = std::filesystem;

namespace {

struct Tally {
    int passed = 0;
    int failed = 0;
};

void check(bool ok, const std::string& what, Tally& tally)
{
    if (ok) {
        ++tally.passed;
    } else {
        ++tally.failed;
        std::cout << "FAIL [e2e] " << what << "\n";
    }
}

// Reads a whole file. Carriage returns are dropped so the expected files still match after
// a Windows checkout has turned the line endings into CRLF.
std::string readText(const fs::path& path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    std::string text = buffer.str();
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

std::vector<std::string> splitLines(const std::string& text)
{
    std::vector<std::string> lines;
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line))
        lines.push_back(line);
    return lines;
}

// Points at the first line where two texts differ, so a failure is easy to read.
std::string firstDifference(const std::string& expected, const std::string& actual)
{
    std::vector<std::string> want = splitLines(expected);
    std::vector<std::string> got = splitLines(actual);
    for (size_t i = 0; i < std::max(want.size(), got.size()); ++i) {
        std::string wantLine = i < want.size() ? want[i] : "<end of text>";
        std::string gotLine = i < got.size() ? got[i] : "<end of text>";
        if (wantLine != gotLine)
            return "line " + std::to_string(i + 1) + "\n    expected: " + wantLine
                   + "\n    actual:   " + gotLine;
    }
    return "(only the final newline differs)";
}

const Diagnostic* firstError(const CompileResult& result)
{
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == Severity::Error)
            return &diagnostic;
    }
    return nullptr;
}

std::vector<fs::path> samplesStartingWith(const std::string& prefixes)
{
    std::vector<fs::path> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(SAMPLES_DIR)) {
        std::string name = entry.path().filename().string();
        if (entry.path().extension() == ".cpp" && prefixes.find(name[0]) != std::string::npos)
            files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

void testValidSample(const Compiler& compiler, const fs::path& source, Tally& tally)
{
    const std::string name = source.filename().string();
    CompileResult result = compiler.compile(readText(source));

    check(result.success && result.errorCount() == 0, name + " compiles without errors", tally);
    if (const Diagnostic* error = firstError(result))
        std::cout << "    first error: line " << error->line << ": " << error->message << "\n";

    // Every stage must have left its result behind for the GUI.
    check(!result.tokens.empty() && result.tokens.back().type == TokenType::EndOfInput,
          name + " token list ends with EndOfInput", tally);
    check(result.parseTree && result.parseTree->label == "Program", name + " has a parse tree", tally);
    check(result.ast && !result.symbols.empty(), name + " has an AST and symbols", tally);

    fs::path expectedPath = source;
    expectedPath.replace_extension(".expected.java");
    const std::string expected = readText(expectedPath);
    check(!expected.empty(), name + " has an .expected.java file", tally);
    check(result.generatedCode == expected,
          name + " Java differs from .expected.java at " + firstDifference(expected, result.generatedCode),
          tally);
}

void testInvalidSample(const Compiler& compiler, const fs::path& source, Tally& tally)
{
    const std::string name = source.filename().string();
    fs::path expectedPath = source;
    expectedPath.replace_extension(".expected.txt");
    std::vector<std::string> expected = splitLines(readText(expectedPath));
    if (expected.size() < 3) {
        check(false, name + " needs an .expected.txt with stage, line and message", tally);
        return;
    }

    CompileResult result = compiler.compile(readText(source));
    check(!result.success && result.generatedCode.empty(), name + " is rejected", tally);
    const Diagnostic* error = firstError(result);
    if (!error) {
        check(false, name + " reports an error", tally);
        return;
    }
    check(stageToString(error->stage) == expected[0],
          name + " fails in stage " + expected[0] + " (got " + stageToString(error->stage) + ")", tally);
    check(std::to_string(error->line) == expected[1],
          name + " error on line " + expected[1] + " (got " + std::to_string(error->line) + ")", tally);
    check(error->message.find(expected[2]) != std::string::npos,
          name + " message contains \"" + expected[2] + "\" (got \"" + error->message + "\")", tally);
}

// The pipeline contract: stop at the first failing stage, keep the rest.
void testPipelineContract(const Compiler& compiler, Tally& tally)
{
    const Automaton* lexerDfa = compiler.store().findById(LEXER_DFA_ID);
    check(lexerDfa && lexerDfa->name == "C++ Lexer DFA" && compiler.store().size() == 4,
          "the compiler stores the lexer DFA under LEXER_DFA_ID", tally);

    CompileResult lexical = compiler.compile("int main() { int a = 1 $ 2; }");
    check(!lexical.tokens.empty() && !lexical.parseTree && !lexical.ast,
          "a lexical error keeps the tokens and stops before parsing", tally);

    CompileResult syntax = compiler.compile("int main() { int a = ; }");
    check(syntax.parseTree && !syntax.ast && syntax.symbols.empty(),
          "a syntax error keeps the partial parse tree and stops before semantics", tally);

    CompileResult semantic = compiler.compile("int main() { int a = 1; b = a; }");
    check(semantic.ast && !semantic.symbols.empty() && semantic.generatedCode.empty()
              && semantic.errorCount() == 1,
          "a semantic error keeps the AST and symbols but generates no Java", tally);

    CompileResult warnings = compiler.compile("int main() { int unused = 2.5; return 0; }");
    check(warnings.success && warnings.errorCount() == 0 && warnings.warningCount() == 2,
          "warnings (narrowing, unused) do not stop the compilation", tally);

    CompileResult empty = compiler.compile("");
    check(!empty.success && empty.errorCount() == 1, "an empty file gives one syntax error", tally);
}

Tally runEndToEndTests()
{
    Tally tally;
    Compiler compiler;
    testPipelineContract(compiler, tally);

    std::vector<fs::path> valid = samplesStartingWith("0123456789");
    std::vector<fs::path> invalid = samplesStartingWith("e");
    check(valid.size() >= 5 && invalid.size() >= 6, "the samples folder was found and is complete", tally);
    for (const fs::path& source : valid)
        testValidSample(compiler, source, tally);
    for (const fs::path& source : invalid)
        testInvalidSample(compiler, source, tally);

    std::cout << "end-to-end: " << valid.size() << " valid and " << invalid.size()
              << " invalid samples\n";
    return tally;
}

}  // namespace

int main()
{
    struct Suite {
        const char* name;
        int (*run)();
    };
    const Suite suites[] = {
        {"automata", runAutomataTests}, {"lexer", runLexerTests},     {"parser", runParserTests},
        {"semantic", runSemanticTests}, {"codegen", runCodegenTests},
        {"regression", runRegressionTests}, {"language", runLanguageTests},
        {"explanation", runExplanationTests},
    };

    int totalFailures = 0;
    for (const Suite& suite : suites) {
        int failures = suite.run();
        std::cout << suite.name << ": " << failures << " failures\n";
        totalFailures += failures;
    }

    Tally endToEnd = runEndToEndTests();
    std::cout << "end-to-end: " << endToEnd.passed << " checks passed, " << endToEnd.failed
              << " failed\n";
    totalFailures += endToEnd.failed;

    std::cout << (totalFailures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED") << "\n";
    return totalFailures == 0 ? 0 : 1;
}
