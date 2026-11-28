// Grammar.cpp
// The C++ productions, and the Grammar class: productions stored as data and the FIRST
// sets the parsers use to choose a production.
#include "Grammar.h"

#include "GrammarData.h"

namespace {

const std::string kEpsilon = "ε";

} // namespace

// The C++ grammar, one plain sequence per production. A choice such as
// ("+" | "-") is written as two productions, and an empty right side means ε.
// Terminals are the lexemes themselves ("int", ";", "<<") or the token-class names
// DIRECTIVE, IDENTIFIER, INT_LITERAL, FLOAT_LITERAL, STRING_LITERAL, CHAR_LITERAL.
std::vector<Production> miniCppProductions()
{
    return {
        {"Program",     {"Header", "int", "main", "(", ")", "Block"}},
        {"Header",      {"DIRECTIVE", "Header"}},
        {"Header",      {"using", "namespace", "std", ";", "Header"}},
        {"Header",      {}},
        {"Block",       {"{", "StmtList", "}"}},
        {"StmtList",    {"Stmt", "StmtList"}},
        {"StmtList",    {}},
        {"Stmt",        {"Declaration"}},
        {"Stmt",        {"AssignStmt"}},
        {"Stmt",        {"IfStmt"}},
        {"Stmt",        {"WhileStmt"}},
        {"Stmt",        {"ForStmt"}},
        {"Stmt",        {"OutputStmt"}},
        {"Stmt",        {"InputStmt"}},
        {"Stmt",        {"ReturnStmt"}},
        {"Stmt",        {"Block"}},
        {"Declaration", {"Type", "IDENTIFIER", "InitOpt", ";"}},
        {"Type",        {"int"}},
        {"Type",        {"float"}},
        {"Type",        {"double"}},
        {"Type",        {"char"}},
        {"Type",        {"bool"}},
        {"Type",        {"string"}},
        {"InitOpt",     {"=", "Expr"}},
        {"InitOpt",     {}},
        {"AssignStmt",  {"Assignment", ";"}},
        {"Assignment",  {"IDENTIFIER", "AssignTail"}},
        {"AssignTail",  {"=", "Expr"}},
        {"AssignTail",  {"+=", "Expr"}},
        {"AssignTail",  {"-=", "Expr"}},
        {"AssignTail",  {"*=", "Expr"}},
        {"AssignTail",  {"/=", "Expr"}},
        {"AssignTail",  {"%=", "Expr"}},
        {"AssignTail",  {"++"}},
        {"AssignTail",  {"--"}},
        {"IfStmt",      {"if", "(", "Expr", ")", "Stmt", "ElsePart"}},
        {"ElsePart",    {"else", "Stmt"}},
        {"ElsePart",    {}},
        {"WhileStmt",   {"while", "(", "Expr", ")", "Stmt"}},
        {"ForStmt",     {"for", "(", "ForInit", "Expr", ";", "Assignment", ")", "Stmt"}},
        {"ForInit",     {"Declaration"}},
        {"ForInit",     {"AssignStmt"}},
        {"OutputStmt",  {"cout", "OutItem", "OutRest", ";"}},
        {"OutItem",     {"<<", "OutValue"}},
        {"OutValue",    {"endl"}},
        {"OutValue",    {"AddExpr"}},   // C++ precedence: << binds tighter than < == && ||
        {"OutRest",     {"OutItem", "OutRest"}},
        {"OutRest",     {}},
        {"InputStmt",   {"cin", ">>", "IDENTIFIER", "InRest", ";"}},
        {"InRest",      {">>", "IDENTIFIER", "InRest"}},
        {"InRest",      {}},
        {"ReturnStmt",  {"return", "Expr", ";"}},
        {"Expr",        {"OrExpr"}},
        {"OrExpr",      {"AndExpr", "OrTail"}},
        {"OrTail",      {"||", "AndExpr", "OrTail"}},
        {"OrTail",      {}},
        {"AndExpr",     {"EqExpr", "AndTail"}},
        {"AndTail",     {"&&", "EqExpr", "AndTail"}},
        {"AndTail",     {}},
        {"EqExpr",      {"RelExpr", "EqTail"}},
        {"EqTail",      {"==", "RelExpr", "EqTail"}},
        {"EqTail",      {"!=", "RelExpr", "EqTail"}},
        {"EqTail",      {}},
        {"RelExpr",     {"AddExpr", "RelTail"}},
        {"RelTail",     {"<", "AddExpr", "RelTail"}},
        {"RelTail",     {">", "AddExpr", "RelTail"}},
        {"RelTail",     {"<=", "AddExpr", "RelTail"}},
        {"RelTail",     {">=", "AddExpr", "RelTail"}},
        {"RelTail",     {}},
        {"AddExpr",     {"MulExpr", "AddTail"}},
        {"AddTail",     {"+", "MulExpr", "AddTail"}},
        {"AddTail",     {"-", "MulExpr", "AddTail"}},
        {"AddTail",     {}},
        {"MulExpr",     {"Unary", "MulTail"}},
        {"MulTail",     {"*", "Unary", "MulTail"}},
        {"MulTail",     {"/", "Unary", "MulTail"}},
        {"MulTail",     {"%", "Unary", "MulTail"}},
        {"MulTail",     {}},
        {"Unary",       {"!", "Unary"}},
        {"Unary",       {"-", "Unary"}},
        {"Unary",       {"Primary"}},
        {"Primary",     {"INT_LITERAL"}},
        {"Primary",     {"FLOAT_LITERAL"}},
        {"Primary",     {"STRING_LITERAL"}},
        {"Primary",     {"CHAR_LITERAL"}},
        {"Primary",     {"true"}},
        {"Primary",     {"false"}},
        {"Primary",     {"IDENTIFIER"}},
        {"Primary",     {"(", "Expr", ")"}},
    };
}

std::vector<Production> cFamilySharedProductions()
{
    // Taken from the C++ list, so the shared rules are written once.
    static const std::vector<std::string> shared = {
        "Block", "StmtList", "Declaration", "InitOpt", "AssignStmt", "Assignment", "AssignTail",
        "IfStmt", "ElsePart", "WhileStmt", "ForStmt", "ForInit", "Expr", "OrExpr", "OrTail",
        "AndExpr", "AndTail", "EqExpr", "EqTail", "RelExpr", "RelTail", "AddExpr", "AddTail",
        "MulExpr", "MulTail", "Unary"};
    std::vector<Production> productions;
    for (const Production& production : miniCppProductions()) {
        for (const std::string& name : shared) {
            if (production.left == name) {
                productions.push_back(production);
                break;
            }
        }
    }
    return productions;
}

std::vector<Production> joined(std::vector<Production> base, const std::vector<Production>& extra)
{
    base.insert(base.end(), extra.begin(), extra.end());
    return base;
}

namespace {

// Adds every element of `source` to `target` and tells whether `target` grew.
bool addAll(std::set<std::string>& target, const std::set<std::string>& source)
{
    const size_t sizeBefore = target.size();
    target.insert(source.begin(), source.end());
    return target.size() != sizeBefore;
}

} // namespace

std::string Production::toString() const
{
    std::string text = left + " →";
    if (right.empty())
        return text + " " + kEpsilon;
    for (const std::string& symbol : right)
        text += " " + symbol;
    return text;
}

const Grammar& Grammar::miniCpp()
{
    return forLanguage(Language::Cpp);
}

const Grammar& Grammar::forLanguage(Language language)
{
    static const Grammar cpp(Language::Cpp, "Program", miniCppProductions());
    static const Grammar java(Language::Java, "Program", miniJavaProductions());
    static const Grammar csharp(Language::CSharp, "Program", miniCSharpProductions());
    static const Grammar python(Language::Python, "Program", miniPythonProductions());
    switch (language) {
    case Language::Cpp:    return cpp;
    case Language::Java:   return java;
    case Language::CSharp: return csharp;
    case Language::Python: return python;
    }
    return cpp;
}

Grammar::Grammar(Language language, std::string startSymbol, std::vector<Production> productions)
    : lang(language), start(std::move(startSymbol)), rules(std::move(productions))
{
    // A symbol is a non-terminal exactly when it appears on the left of some production.
    for (const Production& rule : rules)
        nonTerminalNames.insert(rule.left);
    computeFirstSets();
}

bool Grammar::isNonTerminal(const std::string& symbol) const
{
    return nonTerminalNames.count(symbol) > 0;
}

int Grammar::findProduction(const std::string& left, const std::vector<std::string>& right) const
{
    for (size_t i = 0; i < rules.size(); ++i) {
        if (rules[i].left == left && rules[i].right == right)
            return static_cast<int>(i);
    }
    return -1;
}

// FIRST(X1 X2 ... Xn): the terminals that can begin a string derived from the sequence.
// We take FIRST(X1); only if X1 can vanish (ε in FIRST(X1)) do we also look at X2, and so on.
// If every symbol can vanish, the whole sequence can, so ε is in the result.
std::set<std::string> Grammar::firstOfSequence(const std::vector<std::string>& symbols) const
{
    std::set<std::string> result;
    for (const std::string& symbol : symbols) {
        if (!isNonTerminal(symbol)) {
            result.insert(symbol);
            return result;
        }
        const auto known = first.find(symbol);
        if (known == first.end())
            return result;
        bool canVanish = false;
        for (const std::string& terminal : known->second) {
            if (terminal == kEpsilon)
                canVanish = true;
            else
                result.insert(terminal);
        }
        if (!canVanish)
            return result;
    }
    result.insert(kEpsilon);
    return result;
}

// Fixed-point algorithm: start with empty sets and keep applying
// FIRST(A) ⊇ FIRST(right side) for every production A → right side,
// until one full pass over the productions changes nothing.
void Grammar::computeFirstSets()
{
    for (const std::string& name : nonTerminalNames)
        first[name] = {};

    bool changed = true;
    while (changed) {
        changed = false;
        for (const Production& rule : rules) {
            if (addAll(first[rule.left], firstOfSequence(rule.right)))
                changed = true;
        }
    }
}
