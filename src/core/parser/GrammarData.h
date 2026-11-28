// GrammarData.h
// The productions of each source language's grammar. Each list lives next to its parser's
// documentation (CppGrammar in Grammar.cpp, the others in JavaGrammar.cpp, CSharpGrammar.cpp
// and PythonGrammar.cpp) and is turned into a Grammar object by Grammar::forLanguage().
#pragma once

#include "Grammar.h"

#include <vector>

std::vector<Production> miniCppProductions();
std::vector<Production> miniJavaProductions();
std::vector<Production> miniCSharpProductions();
std::vector<Production> miniPythonProductions();

// The productions Java and C# share with C++ (and with each other): Block,
// StmtList, Declaration, assignments, if / else, while, for and the expression levels from
// Expr down to Unary. Each language adds its own Program, Stmt, Type and Primary rules.
std::vector<Production> cFamilySharedProductions();

// Appends `extra` to `base` (the grammar files build their lists this way).
std::vector<Production> joined(std::vector<Production> base, const std::vector<Production>& extra);
