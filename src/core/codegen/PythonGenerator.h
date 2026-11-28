// PythonGenerator.h
// Translation to Python 3. Python is the target that differs most from the C family:
//   - no declarations and no block scope: an inner variable that would hide an outer one is
//     renamed, and a for loop becomes a while loop;
//   - '/' always gives a float and '//' and '%' round toward minus infinity, while C-family
//     integer division rounds toward zero: helpers _div and _mod keep the C-family meaning;
//   - no char type: a char is a one-letter string, turned into its code with ord() whenever
//     it is used as a number, and back with chr();
//   - no 32-bit float: a C++/Java/C# float is rounded to 32 bits after every operation
//     (helper _f32), so it holds exactly the value the source program would compute;
//   - print() and str() write numbers and booleans the Python way, so values are formatted
//     with the source language's rules instead.
#pragma once

#include "CodeGenerator.h"
#include "GeneratorSupport.h"

#include <set>
#include <string>
#include <vector>

class PythonGenerator : public CodeGenerator {
public:
    Language target() const override { return Language::Python; }
    std::string generate(const AstNode& program, const GenerationContext& context,
                         std::vector<Diagnostic>& diagnostics) override;

private:
    struct Expr {
        std::string text;
        int precedence = 0;
    };

    // Statements
    void emitStatements(const AstNode& block, bool dropFinalReturnZero);
    void emitStatement(const AstNode& node);
    void emitSuite(const AstNode* body);
    void emitIf(const AstNode& node, const std::string& keyword);
    void emitWhile(const AstNode& node);
    void emitFor(const AstNode& node);
    void emitForRange(const AstNode& node);
    void emitPrint(const AstNode& node);
    void emitRead(const AstNode& node);
    void emitReturn(const AstNode& node);
    void emitDeclaration(const AstNode& node);
    void emitAssignment(const AstNode& node);

    // Expressions
    Expr expression(const AstNode& node);
    Expr literal(const AstNode& node);
    Expr binary(const AstNode& node);
    Expr unary(const AstNode& node);
    Expr cast(const AstNode& node);
    Expr inputToken(const AstNode& node);
    Expr inputLine(const AstNode& node);
    Expr asNumber(const AstNode& node);          // a char becomes its code
    Expr asBoolean(const AstNode& node);         // a real True/False value
    Expr textOf(const AstNode& node);            // the text the source language would print
    Expr convertedTo(const AstNode& node, const std::string& targetType);
    Expr convertedTo(const Expr& value, const std::string& valueType, const std::string& targetType);
    Expr roundedIfFloat(const Expr& value, const std::string& type);
    std::string printItem(const AstNode& node);

    std::string helperCode() const;
    void use(const std::string& helper) { helpers.insert(helper); }
    void line(const std::string& text);

    GenerationContext context;
    std::vector<Diagnostic>* diagnostics = nullptr;
    codegen::LocalNames names{codegen::LocalNames::Policy::RenameIfVisible, {}};
    std::set<std::string> helpers;
    bool readsWords = false;     // the program reads word by word (then lines must share it)
    std::string body;
    int indentLevel = 0;
};
