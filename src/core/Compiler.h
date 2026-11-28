// Compiler.h
// Runs the whole pipeline for any pair of languages:
//   source text → lexer (DFA of the source language) → tokens
//               → parser (grammar of the source language) → derivation tree + shared AST
//               → semantic analysis (symbol table, types) → generator of the target language
// and collects every intermediate result so the GUI can display each stage.
#pragma once

#include "Diagnostic.h"
#include "Language.h"
#include "automata/AutomatonStore.h"
#include "lexer/Token.h"
#include "parser/Ast.h"
#include "parser/ParseTree.h"
#include "semantic/SymbolTable.h"

#include <memory>
#include <string>
#include <vector>

struct CompileResult {
    Language sourceLanguage = Language::Cpp;
    Language targetLanguage = Language::Java;
    int lexerId = 0;             // the automaton that tokenised the source

    std::vector<Token> tokens;
    std::unique_ptr<ParseTreeNode> parseTree;
    std::unique_ptr<AstNode> ast;
    std::vector<Symbol> symbols;
    std::vector<Diagnostic> diagnostics;
    std::string generatedCode;   // the program in the target language
    bool success = false;        // true when every stage passed without errors

    int errorCount() const;
    int warningCount() const;
};

class Compiler {
public:
    // The constructor builds the lexer DFA of every source language and inserts a copy of each
    // into the store (IDs 1 to 4, see lexerDfaIdFor).
    Compiler();

    // C++ → Java with the C++ lexer DFA (the original pipeline).
    CompileResult compile(const std::string& source) const;

    // C++ → Java, tokenising with the automaton stored under `lexerId` (brief 4.2: tokens
    // "according to the rules of a selected automaton"). If there is no such automaton, or it
    // cannot drive a lexer (see Lexer::whyUnusable), the result holds one lexical error saying why.
    CompileResult compile(const std::string& source, int lexerId) const;

    // Any source language to any other target language, with the source language's lexer DFA.
    CompileResult compile(const std::string& source, Language from, Language to) const;

    // The same with a selected lexer automaton. The automaton must be a usable DFA, and if it
    // is the built-in lexer of another language it is refused with an explanation.
    CompileResult compile(const std::string& source, Language from, Language to, int lexerId) const;

    AutomatonStore& store() { return automata; }
    const AutomatonStore& store() const { return automata; }

    // The compiler keeps its own copy of each lexer DFA, so whatever happens to the store
    // (even removing ID 1) cannot leave the compiler without a lexer.
    const Automaton& lexerDfa() const { return builtInLexers[0]; }
    const Automaton& lexerDfa(Language language) const;

    // The automaton compile(source, id) would use, or nullptr if there is none with that ID.
    const Automaton* findLexer(int lexerId) const;

    // Why the automaton cannot tokenise a program of `language`, or "" when it can.
    std::string whyLexerUnusable(const Automaton& dfa, Language language) const;

private:
    std::vector<Automaton> builtInLexers;   // one per language, in allLanguages() order
    AutomatonStore automata;
};
