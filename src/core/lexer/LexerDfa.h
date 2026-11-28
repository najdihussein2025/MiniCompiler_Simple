// LexerDfa.h
// The hand-designed DFAs that recognise the tokens of each source language (identifiers,
// numbers, strings, operators, comments, ...). Each one is a normal Automaton so it can be
// stored in the array of structures, drawn, and selected as the lexer on the Compiler page.
//
// The four DFAs are built from the same "token families" (see LexerDfa.cpp) so that the
// differences between the languages are easy to see:
//   C++    : #directives, 'c' char literals, // and /* */ comments
//   Java   : no directives, '.' '[' ']' separators, 2.5f float literals
//   C#     : the same token classes as Java
//   Python : # comments, strings in '...' or "...", no braces, no char literals,
//                '//' is floor division, ':' separator, '**' recognised (to be refused)
#pragma once

#include "../Language.h"
#include "../automata/Automaton.h"

#include <string>
#include <vector>

constexpr int LEXER_DFA_ID = 1;   // the C++ lexer (see lexerDfaIdFor for the others)

// The C++ lexer DFA (ID 1).
Automaton buildLexerDfa();

// The lexer DFA of any source language (ID = lexerDfaIdFor(language)).
Automaton buildLexerDfa(Language language);

// The keyword list used after the identifier DFA accepts a word.
bool isKeyword(const std::string& word);                       // C++
bool isKeyword(Language language, const std::string& word);
std::vector<std::string> keywords(Language language);          // sorted, for docs and the GUI
