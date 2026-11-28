// Compiler.cpp
// Runs the stages one after the other (lexer → parser → semantic analysis → generator)
// and stops at the first stage that reports an error.
#include "Compiler.h"

#include "Frontend.h"
#include "codegen/CodeGenerator.h"
#include "lexer/Lexer.h"
#include "lexer/LexerDfa.h"
#include "semantic/SemanticAnalyzer.h"

namespace {

int countDiagnostics(const std::vector<Diagnostic>& diagnostics, Severity severity)
{
    int count = 0;
    for (const Diagnostic& diagnostic : diagnostics) {
        if (diagnostic.severity == severity)
            ++count;
    }
    return count;
}

// A stage "failed" when it added at least one error after position `firstNew` in the list.
bool hasNewErrors(const std::vector<Diagnostic>& diagnostics, size_t firstNew)
{
    for (size_t i = firstNew; i < diagnostics.size(); ++i) {
        if (diagnostics[i].severity == Severity::Error)
            return true;
    }
    return false;
}

}  // namespace

int CompileResult::errorCount() const
{
    return countDiagnostics(diagnostics, Severity::Error);
}

int CompileResult::warningCount() const
{
    return countDiagnostics(diagnostics, Severity::Warning);
}

Compiler::Compiler()
{
    // A copy of each lexer DFA lives in the array of structures (the AutomatonStore), so the
    // Compiler page can choose and draw them.
    for (Language language : allLanguages()) {
        builtInLexers.push_back(buildLexerDfa(language));
        automata.insert(builtInLexers.back());
    }
}

const Automaton& Compiler::lexerDfa(Language language) const
{
    for (const Automaton& dfa : builtInLexers) {
        if (dfa.id == lexerDfaIdFor(language))
            return dfa;
    }
    return builtInLexers.front();
}

// The store is searched first, so an automaton the user inserted is the one used. A built-in
// lexer that was deleted from the store is still found through the compiler's own copy.
const Automaton* Compiler::findLexer(int lexerId) const
{
    if (const Automaton* stored = automata.findById(lexerId))
        return stored;
    for (const Automaton& dfa : builtInLexers) {
        if (dfa.id == lexerId)
            return &dfa;
    }
    return nullptr;
}

std::string Compiler::whyLexerUnusable(const Automaton& dfa, Language language) const
{
    const std::string problem = Lexer::whyUnusable(dfa);
    if (!problem.empty())
        return problem;
    // A user-built automaton (no language) may be used for any source; the hand-designed lexer
    // of one language is refused for another, because the token classes differ.
    if (!dfa.language.empty() && dfa.language != languageName(language)) {
        return "it is the lexer of " + dfa.language + ", but the program is written in " +
               languageName(language) + " (the token classes differ: for example " +
               (language == Language::Python || dfa.language == languageName(Language::Python)
                    ? std::string("'#' starts a comment in Python but not in the C family")
                    : std::string("only Java and C# accept 2.5f, only C++ has #include")) +
               "). Select the " + languageName(language) + " lexer (ID " +
               std::to_string(lexerDfaIdFor(language)) + ")";
    }
    return "";
}

CompileResult Compiler::compile(const std::string& source) const
{
    return compile(source, Language::Cpp, Language::Java, LEXER_DFA_ID);
}

CompileResult Compiler::compile(const std::string& source, int lexerId) const
{
    return compile(source, Language::Cpp, Language::Java, lexerId);
}

CompileResult Compiler::compile(const std::string& source, Language from, Language to) const
{
    return compile(source, from, to, lexerDfaIdFor(from));
}

// The classic front-end pipeline, then the generator. Each stage only runs when the previous
// one found no errors, because its input would be unreliable; what was already built stays in
// the result.
CompileResult Compiler::compile(const std::string& source, Language from, Language to,
                                int lexerId) const
{
    CompileResult result;
    result.sourceLanguage = from;
    result.targetLanguage = to;
    result.lexerId = lexerId;

    const Automaton* dfa = findLexer(lexerId);
    const std::string problem = dfa == nullptr ? "there is no automaton with this ID in the store"
                                               : whyLexerUnusable(*dfa, from);
    if (!problem.empty()) {
        result.diagnostics.push_back({Stage::Lexical, Severity::Error, 0, 0,
                                      "Automaton " + std::to_string(lexerId) +
                                          " cannot be used as the lexer: " + problem});
        return result;
    }

    result.tokens = tokenizeSource(from, *dfa, source, result.diagnostics);
    if (hasNewErrors(result.diagnostics, 0))
        return result;

    size_t firstSyntaxDiagnostic = result.diagnostics.size();
    ParseResult parsed = parseSource(from, result.tokens, result.diagnostics);
    result.parseTree = std::move(parsed.parseTree);
    result.ast = std::move(parsed.ast);
    if (!parsed.ok || !result.ast || hasNewErrors(result.diagnostics, firstSyntaxDiagnostic))
        return result;

    SemanticAnalyzer analyzer(from);
    bool semanticOk = analyzer.analyze(*result.ast, result.diagnostics);
    result.symbols = analyzer.symbols().allSymbols();
    if (!semanticOk)
        return result;

    if (from == to) {
        result.diagnostics.push_back({Stage::Translation, Severity::Error, 0, 0,
                                      "The source and the target are both " +
                                          targetName(from) +
                                          ": choose a different target language to translate"});
        return result;
    }

    const size_t firstTranslationDiagnostic = result.diagnostics.size();
    std::unique_ptr<CodeGenerator> generator = makeGenerator(to);
    GenerationContext context;
    context.source = from;
    std::string code = generator->generate(*result.ast, context, result.diagnostics);
    if (hasNewErrors(result.diagnostics, firstTranslationDiagnostic))
        return result;

    result.generatedCode = code;
    result.success = true;
    return result;
}
