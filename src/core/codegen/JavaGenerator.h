// JavaGenerator.h
// Translation (brief 4.4): walks the type-annotated AST and writes an equivalent Java program.
// Where C++ and Java differ (bool vs boolean, int used as a condition, cin vs Scanner, ...)
// the generator uses the types found by semantic analysis to keep the same meaning.
#pragma once

#include "CodeGenerator.h"

#include <map>
#include <string>
#include <vector>

class JavaGenerator : public CodeGenerator {
public:
    Language target() const override { return Language::Java; }
    std::string generate(const AstNode& program, const GenerationContext& context,
                         std::vector<Diagnostic>& diagnostics) override;

    // C++ → Java (the original translation).
    std::string generate(const AstNode& program);

private:
    // A piece of Java expression text plus the precedence of its outermost operator,
    // used to decide where parentheses are needed when it becomes part of a bigger expression.
    struct JavaExpr {
        std::string text;
        int precedence = 0;
    };

    // A local variable as it appears in the Java output (it may have been renamed).
    struct JavaLocal {
        std::string javaName;
        std::string type;      // C++ type
    };

    // Statements
    void emitStatements(const AstNode& block, bool dropFinalReturnZero);
    void emitStatement(const AstNode& node);
    void emitBlock(const AstNode& block);
    void emitBody(const AstNode* body);
    void emitIf(const AstNode& node, const std::string& prefix);
    void emitWhile(const AstNode& node);
    void emitFor(const AstNode& node);
    void emitForRange(const AstNode& node);
    void emitPrint(const AstNode& node);
    void emitRead(const AstNode& node);
    void emitReturn(const AstNode& node);
    std::string declarationText(const AstNode& node);
    std::string assignmentText(const AstNode& node);
    std::string simpleStatementText(const AstNode& node);
    std::string printArgument(const AstNode& print, size_t itemCount);

    // Expressions
    JavaExpr expression(const AstNode& node);
    JavaExpr literal(const AstNode& node);
    JavaExpr binary(const AstNode& node);
    JavaExpr unary(const AstNode& node);
    JavaExpr operand(const AstNode& node, const std::string& op, bool comparesBooleans);
    JavaExpr asNumber(const AstNode& node);
    JavaExpr asBoolean(const AstNode& node);
    JavaExpr convertedTo(const AstNode& node, const std::string& targetType);
    JavaExpr cast(const AstNode& node);
    JavaExpr inputLine(const AstNode& node);
    JavaExpr textOf(const AstNode& node);      // the text the source language would print
    std::string condition(const AstNode& node);
    std::string loopCondition(const AstNode& node);   // condition() that javac cannot fold
    std::string printPart(const AstNode& node);
    std::string assembleClass() const;

    // Names and scopes
    void enterScope();
    void exitScope();
    std::string declareLocal(const std::string& name, const std::string& type);
    const JavaLocal* findLocal(const std::string& name) const;
    bool javaNameVisible(const std::string& candidate) const;
    std::string javaName(const std::string& name) const;
    std::string typeOfVariable(const std::string& name) const;

    void line(const std::string& text);

    GenerationContext context;
    std::vector<Diagnostic>* diagnostics = nullptr;
    std::vector<std::map<std::string, JavaLocal>> scopes;
    std::string body;               // statements of main, collected before the header is written
    int indentLevel = 0;
    bool usesScanner = false;       // cin appeared: import Scanner and create `input`
    bool usesFormatNumber = false;  // a float/double is printed: add the formatNumber helper
    bool usesFormatFloat = false;   // a float is printed in Java/C# style: add formatFloat
    bool usesReadLine = false;      // input() / Console.ReadLine(): add the readLine helper
};
