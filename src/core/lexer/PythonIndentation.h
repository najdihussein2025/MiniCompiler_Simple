// PythonIndentation.h
// Python marks blocks by indentation, which a finite automaton cannot count: the depth of
// nesting is unbounded, and recognising it needs a stack (it is not a regular property).
// So Python's lexical analysis has two steps:
//   1. the lexer DFA cuts each line into tokens, exactly as for the other languages;
//   2. this pass looks at where each line starts and adds the layout tokens the grammar uses:
//        NEWLINE  at the end of every logical line,
//        INDENT   when a line starts further right than the line before (a block opens),
//        DEDENT   for every block that closes when a line starts further left.
// It keeps a stack of indentation columns, the classic algorithm of the Python tokenizer.
// Inside parentheses a line break is not the end of the statement (implicit line joining).
#pragma once

#include "../Diagnostic.h"
#include "Token.h"

#include <string>
#include <vector>

std::vector<Token> addPythonLayoutTokens(const std::vector<Token>& tokens, const std::string& source,
                                         std::vector<Diagnostic>& diagnostics);
