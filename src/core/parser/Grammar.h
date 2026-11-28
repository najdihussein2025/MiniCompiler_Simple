// Grammar.h
// A context-free grammar stored as data (brief 4.3): G = (VT, VN, P, S). There is one grammar
// per source language (C++, Java, C#, Python). Each parser follows its own
// grammar's productions, and after every parse the tree is checked against them. The FIRST
// sets tell the predictive parser which production to choose from the current token.
#pragma once

#include "../Language.h"

#include <map>
#include <set>
#include <string>
#include <vector>

struct Production {
    std::string left;                 // non-terminal, e.g. "Stmt"
    std::vector<std::string> right;   // symbols; empty vector means ε
    std::string toString() const;     // "Stmt → Declaration" / "ElsePart → ε"
};

class Grammar {
public:
    static const Grammar& miniCpp();  // the C++ grammar (built once)
    static const Grammar& forLanguage(Language language);   // each grammar is built once

    Language language() const { return lang; }

    const std::string& startSymbol() const { return start; }
    const std::vector<Production>& productions() const { return rules; }
    bool isNonTerminal(const std::string& symbol) const;

    const std::map<std::string, std::set<std::string>>& firstSets() const { return first; }

    // Index of the production "left → right", or -1. Used to check the finished parse tree.
    int findProduction(const std::string& left, const std::vector<std::string>& right) const;

    // FIRST of a whole right-hand side ("ε" included when it can derive the empty string).
    std::set<std::string> firstOfSequence(const std::vector<std::string>& symbols) const;

private:
    Grammar(Language language, std::string startSymbol, std::vector<Production> productions);
    void computeFirstSets();

    Language lang = Language::Cpp;
    std::string start;
    std::vector<Production> rules;
    std::set<std::string> nonTerminalNames;
    std::map<std::string, std::set<std::string>> first;    // "ε" is used for the empty string
};
