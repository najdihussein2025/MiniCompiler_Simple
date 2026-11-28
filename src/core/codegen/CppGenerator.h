// CppGenerator.h
// Translation to C++: walks the type-annotated AST and writes an equivalent C++17 program.
// C++ is close to the other C-family sources, so most statements are copied as they are; the
// work is in the places where C++ means something else: integer // and % from Python (C++
// rounds toward zero), input that Java reads with a Scanner, strings joined with numbers
// (Java and C# do it, C++ needs an explicit conversion), and how numbers and booleans are
// printed (the program must print exactly what the source language would).
#pragma once

#include "CodeGenerator.h"
#include "GeneratorSupport.h"

#include <set>
#include <string>
#include <vector>

class CppGenerator : public CodeGenerator {
public:
    Language target() const override { return Language::Cpp; }
    std::string generate(const AstNode& program, const GenerationContext& context,
                         std::vector<Diagnostic>& diagnostics) override;

private:
    struct Expr {
        std::string text;
        int precedence = 0;
    };

    // Statements
    void emitStatements(const AstNode& block);
    void emitStatement(const AstNode& node);
    void emitBody(const AstNode* body);
    void emitIf(const AstNode& node, const std::string& prefix);
    void emitFor(const AstNode& node);
    void emitForRange(const AstNode& node);
    void emitPrint(const AstNode& node);
    void emitRead(const AstNode& node);
    void emitReturn(const AstNode& node);
    std::string declarationText(const AstNode& node);
    std::string assignmentText(const AstNode& node);
    std::string simpleStatementText(const AstNode& node);

    // Expressions
    Expr expression(const AstNode& node);
    Expr literal(const AstNode& node);
    Expr binary(const AstNode& node);
    Expr unary(const AstNode& node);
    Expr cast(const AstNode& node);
    Expr inputToken(const AstNode& node);
    Expr inputLine(const AstNode& node);
    Expr asStdString(const AstNode& node);       // a string expression of type std::string
    Expr textOf(const AstNode& node);            // any value as the text the source would print
    Expr asBoolean(const AstNode& node);
    Expr convertedTo(const AstNode& node, const std::string& targetType);
    std::string printItem(const AstNode& node);

    std::string helperCode() const;
    void use(const std::string& helper) { helpers.insert(helper); }
    void line(const std::string& text);

    GenerationContext context;
    std::vector<Diagnostic>* diagnostics = nullptr;
    codegen::LocalNames names{codegen::LocalNames::Policy::Allow, {}};
    std::set<std::string> helpers;   // helper functions the program needs
    std::string body;
    int indentLevel = 0;
};
