// CSharpGenerator.h
// Translation to C#. C# is close to Java: conditions must be bool, a narrowing conversion needs
// a cast, a local variable may not hide another one (C# is even stricter: `{ int x; } int x;`
// is refused too, so every declaration gets a name of its own). Where C# differs from the
// source language the generator adds what keeps the meaning:
//   - the program runs with the invariant culture, so 2.5 is never printed or read as "2,5";
//   - numbers and booleans are printed by the source language's rules (C# prints 10.0 as "10"
//     and true as "True");
//   - Python's // and % (rounding down) use helpers FloorDiv and FloorMod;
//   - input read word by word (cin, Scanner) uses a small reader, since C# reads lines.
#pragma once

#include "CodeGenerator.h"
#include "GeneratorSupport.h"

#include <set>
#include <string>
#include <vector>

class CSharpGenerator : public CodeGenerator {
public:
    Language target() const override { return Language::CSharp; }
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
    Expr inputToken(const std::string& type);
    Expr inputLine(const AstNode& node);
    Expr asNumber(const AstNode& node);
    Expr asBoolean(const AstNode& node);
    Expr textOf(const AstNode& node);
    Expr convertedTo(const AstNode& node, const std::string& targetType);
    std::string condition(const AstNode& node);

    std::string helperCode() const;
    void use(const std::string& helper) { helpers.insert(helper); }
    void line(const std::string& text);
    void openBrace(const std::string& header);
    void closeBrace();

    GenerationContext context;
    std::vector<Diagnostic>* diagnostics = nullptr;
    codegen::LocalNames names{codegen::LocalNames::Policy::UniqueInProgram, {}};
    std::set<std::string> helpers;
    bool readsWords = false;
    std::string body;
    int indentLevel = 0;
};
