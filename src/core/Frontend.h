// Frontend.h
// The front end of the compiler for each source language, in one place: which keyword table
// and literal rules the lexer uses, whether layout tokens are added (Python), and which
// recursive-descent parser reads the tokens. Every front end ends with the same shared AST.
#pragma once

#include "Diagnostic.h"
#include "Language.h"
#include "automata/Automaton.h"
#include "lexer/Token.h"
#include "parser/ParserBase.h"

#include <string>
#include <vector>

// Lexical analysis with the given DFA (normally lexerDfaIdFor(language), but any suitable
// stored DFA can be selected).
std::vector<Token> tokenizeSource(Language language, const Automaton& dfa, const std::string& source,
                                  std::vector<Diagnostic>& diagnostics);

// Syntax analysis with the language's own parser and grammar.
ParseResult parseSource(Language language, const std::vector<Token>& tokens,
                        std::vector<Diagnostic>& diagnostics);
