// Lexer.h
// Lexical analysis (brief 4.2): converts the program text into tokens by running the lexer DFA
// with the "maximal munch" rule (always take the longest token the DFA accepts).
// The engine is the same for every source language: only the DFA it runs and the keyword
// table it looks words up in change. (Python then adds NEWLINE / INDENT / DEDENT tokens
// in a separate pass, see PythonIndentation.h.)
#pragma once

#include "../Diagnostic.h"
#include "../Language.h"
#include "../automata/Automaton.h"
#include "Token.h"

#include <cstddef>
#include <string>
#include <vector>

class Lexer {
public:
    // `language` chooses the keyword table and the literal rules (in Python '...' is a
    // string, in the C family it is a char).
    explicit Lexer(const Automaton& dfa, Language language = Language::Cpp);

    // Any stored automaton can drive the lexer if it is a DFA whose accepting states name a
    // token class (State::acceptToken). Returns "" when `dfa` can, otherwise the reason why not.
    static std::string whyUnusable(const Automaton& dfa);

    // Always ends the vector with an EndOfInput token. Unknown characters become Error tokens
    // and a Diagnostic (stage Lexical) is added.
    std::vector<Token> tokenize(const std::string& source, std::vector<Diagnostic>& diagnostics) const;

private:
    // Result of one maximal-munch walk through the DFA.
    struct Match {
        std::size_t length = 0;   // length of the longest accepted prefix (0 = nothing accepted)
        int acceptState = -1;     // DFA state reached at the end of that prefix
    };

    // The DFA's transition function as a table: transitionTable[state][byte] = next state,
    // or -1 when there is no move. Built once from the Automaton, so the lexer keeps no
    // reference to it and does one table lookup per character.
    std::vector<std::vector<int>> transitionTable;
    std::vector<std::string> acceptTokens;   // per state: token class name, "" = not accepting
    int startState = 0;
    Language language = Language::Cpp;

    int nextState(int state, char c) const;   // -1 when the DFA has no move
    Match longestMatch(const std::string& source, std::size_t start) const;
};
