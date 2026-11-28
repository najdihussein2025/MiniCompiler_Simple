// SemanticAnalyzer.h
// Semantic analysis (brief 4.4): checks that a syntactically correct program also makes sense —
// variables declared before use, no redeclaration, compatible types — and annotates every
// expression node of the AST with its type (later used by the Java generator).
#pragma once

#include "../Diagnostic.h"
#include "../Language.h"
#include "../parser/Ast.h"
#include "SymbolTable.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

class SemanticAnalyzer {
public:
    // The rules that differ between the languages (which conditions are allowed, what '+' does
    // with a string and a number, whether a variable is declared by its first assignment, ...)
    // follow the source language.
    explicit SemanticAnalyzer(Language source = Language::Cpp) : language(source) {}

    // Returns true when no *errors* were found (warnings are allowed).
    bool analyze(AstNode& program, std::vector<Diagnostic>& diagnostics);

    const SymbolTable& symbols() const { return table; }

private:
    // Statements
    void checkStatementList(AstNode& block);
    void checkStatement(AstNode& node);
    void checkSubStatement(AstNode* node);
    void checkDeclaration(AstNode& node);
    void checkAssignment(AstNode& node);
    void checkCompoundAssignment(const AstNode& node, const std::string& targetType,
                                 const std::string& valueType);
    void checkIncrement(const AstNode& node, const std::string& targetType);
    void checkCondition(AstNode* condition, const std::string& statementName);
    void checkFor(AstNode& node);
    void checkForRange(AstNode& node);
    void checkPrint(AstNode& node);
    void checkRead(AstNode& node);
    void checkReturn(AstNode& node);

    // Expressions: each returns the type it wrote into node.type ("error" when it cannot be typed).
    std::string checkExpression(AstNode& node);
    void checkLiteral(AstNode& node, const std::string& type);
    std::string checkVariable(AstNode& node);
    std::string checkUnary(AstNode& node);
    std::string checkBinary(AstNode& node);
    std::string arithmeticType(const AstNode& node, const std::string& left, const std::string& right);
    std::string joinedStringType(const AstNode& node);
    std::string comparisonType(const AstNode& node, const std::string& left, const std::string& right);
    std::string logicalType(const AstNode& node, const std::string& left, const std::string& right);
    std::string pythonDivisionType(const AstNode& node, const std::string& left, const std::string& right);
    std::string checkCast(AstNode& node);
    std::string checkInputLine(AstNode& node);

    // Scopes: a block opens one in the C family; a Python function has a single scope.
    void openScope();
    void closeScope();
    // Python: `x = value` declares x when x is new (its type is the value's type).
    bool declareByAssignment(AstNode& node, const std::string& valueType);
    void insertHoistedDeclarations(AstNode& program);
    // A type name with the source language's spelling, for messages ("boolean", "String").
    std::string typeName(const std::string& type) const;
    std::string withArticleIn(const std::string& type) const;

    // Rule 3 (type mismatch) and warning 2 (narrowing) for "target <- value". `where` is the
    // declaration or assignment node (its name and position are used in the messages).
    void checkValueFits(const std::string& targetType, const std::string& valueType,
                        const AstNode& where);
    void warnIfNarrowing(const std::string& targetType, const std::string& valueType,
                         const AstNode& where);
    void warnIfCharOutOfRange(const std::string& targetType, const AstNode& value);

    // Name resolution for a node that names a variable (Variable, Assign or VarDecl).
    // resolve() reports "not declared" and returns nullptr for an unknown name; readVariable()
    // also marks the variable as used and warns if it has no value yet.
    Symbol* resolve(const AstNode& reference);
    Symbol* readVariable(const AstNode& reference);

    void reportUnusedVariables();
    // Every message points at the line and column of the node it is about.
    void error(const AstNode& where, const std::string& message);
    void warning(const AstNode& where, const std::string& message);

    Language language = Language::Cpp;
    SymbolTable table;
    std::vector<Diagnostic>* out = nullptr;
    bool foundError = false;
    // (name, declaration line) of variables already warned about "used before assigned",
    // so each variable gets that warning only once.
    std::set<std::pair<std::string, int>> warnedUninitialized;

    int statementDepth = 0;       // 0 = a statement directly in main (or at Python's top level)
    int conditionDepth = 0;       // > 0 while checking an if / while condition (Python truthiness)
    // Python variables first assigned inside a block: declared at the top of the program.
    struct Hoisted {
        std::string name;
        std::string type;
        int line = 0;
        int column = 0;
    };
    std::vector<Hoisted> hoisted;

    // Java and C# refuse a local variable that hides another one; C# also refuses
    // `{ int x; } int x;`. For each open scope: the names declared in it, and the names
    // declared in the blocks inside it that are already closed.
    std::vector<std::set<std::string>> declaredHere;
    std::vector<std::set<std::string>> declaredInside;
    void checkHiding(const AstNode& declaration);
};
