// ast_builders.h
// Small helpers that build AST nodes by hand, so the semantic analysis and Java generation
// tests do not depend on the lexer and the parser.
#pragma once

#include "core/parser/Ast.h"

#include <memory>
#include <string>

using AstPtr = std::unique_ptr<AstNode>;

inline AstPtr makeNode(AstKind kind, int line = 1)
{
    AstPtr node = std::make_unique<AstNode>();
    node->kind = kind;
    node->line = line;
    return node;
}

inline void add(AstNode& parent, AstPtr child)
{
    if (child)
        parent.children.push_back(std::move(child));
}

inline AstPtr makeLiteral(const std::string& value, const std::string& dataType, int line = 1)
{
    AstPtr node = makeNode(AstKind::Literal, line);
    node->value = value;
    node->dataType = dataType;
    return node;
}

inline AstPtr makeInt(const std::string& value)    { return makeLiteral(value, "int"); }
inline AstPtr makeDouble(const std::string& value) { return makeLiteral(value, "double"); }
inline AstPtr makeBool(bool value)                 { return makeLiteral(value ? "true" : "false", "bool"); }
inline AstPtr makeChar(const std::string& quoted)  { return makeLiteral(quoted, "char"); }
inline AstPtr makeString(const std::string& text)  { return makeLiteral("\"" + text + "\"", "string"); }

inline AstPtr makeVar(const std::string& name, int line = 1)
{
    AstPtr node = makeNode(AstKind::Variable, line);
    node->name = name;
    return node;
}

inline AstPtr makeBinary(const std::string& op, AstPtr left, AstPtr right, int line = 1)
{
    AstPtr node = makeNode(AstKind::Binary, line);
    node->op = op;
    add(*node, std::move(left));
    add(*node, std::move(right));
    return node;
}

inline AstPtr makeUnary(const std::string& op, AstPtr operand, int line = 1)
{
    AstPtr node = makeNode(AstKind::Unary, line);
    node->op = op;
    add(*node, std::move(operand));
    return node;
}

inline AstPtr makeDecl(const std::string& type, const std::string& name, AstPtr init = nullptr,
                       int line = 1)
{
    AstPtr node = makeNode(AstKind::VarDecl, line);
    node->dataType = type;
    node->name = name;
    add(*node, std::move(init));
    return node;
}

inline AstPtr makeAssign(const std::string& name, const std::string& op, AstPtr value = nullptr,
                         int line = 1)
{
    AstPtr node = makeNode(AstKind::Assign, line);
    node->name = name;
    node->op = op;
    add(*node, std::move(value));
    return node;
}

inline AstPtr makeIf(AstPtr condition, AstPtr thenStmt, AstPtr elseStmt = nullptr)
{
    AstPtr node = makeNode(AstKind::If, condition ? condition->line : 1);
    add(*node, std::move(condition));
    add(*node, std::move(thenStmt));
    add(*node, std::move(elseStmt));
    return node;
}

inline AstPtr makeWhile(AstPtr condition, AstPtr body)
{
    AstPtr node = makeNode(AstKind::While, condition ? condition->line : 1);
    add(*node, std::move(condition));
    add(*node, std::move(body));
    return node;
}

inline AstPtr makeFor(AstPtr init, AstPtr condition, AstPtr update, AstPtr body)
{
    AstPtr node = makeNode(AstKind::For, init ? init->line : 1);
    add(*node, std::move(init));
    add(*node, std::move(condition));
    add(*node, std::move(update));
    add(*node, std::move(body));
    return node;
}

inline AstPtr makeEndl() { return makeNode(AstKind::Endl); }

inline AstPtr makeReturn(AstPtr value, int line = 1)
{
    AstPtr node = makeNode(AstKind::Return, line);
    add(*node, std::move(value));
    return node;
}

inline AstPtr makeRead(const std::string& first, const std::string& second = "", int line = 1)
{
    AstPtr node = makeNode(AstKind::Read, line);
    add(*node, makeVar(first, line));
    if (!second.empty())
        add(*node, makeVar(second, line));
    return node;
}

// Up to eight children; longer lists are built with add().
inline AstPtr makeWithChildren(AstKind kind, AstPtr a, AstPtr b, AstPtr c, AstPtr d, AstPtr e,
                               AstPtr f, AstPtr g, AstPtr h)
{
    AstPtr node = makeNode(kind);
    add(*node, std::move(a));
    add(*node, std::move(b));
    add(*node, std::move(c));
    add(*node, std::move(d));
    add(*node, std::move(e));
    add(*node, std::move(f));
    add(*node, std::move(g));
    add(*node, std::move(h));
    return node;
}

inline AstPtr makeBlock(AstPtr a = nullptr, AstPtr b = nullptr, AstPtr c = nullptr,
                        AstPtr d = nullptr, AstPtr e = nullptr, AstPtr f = nullptr,
                        AstPtr g = nullptr, AstPtr h = nullptr)
{
    return makeWithChildren(AstKind::Block, std::move(a), std::move(b), std::move(c),
                            std::move(d), std::move(e), std::move(f), std::move(g), std::move(h));
}

inline AstPtr makePrint(AstPtr a, AstPtr b = nullptr, AstPtr c = nullptr, AstPtr d = nullptr,
                        AstPtr e = nullptr, AstPtr f = nullptr, AstPtr g = nullptr,
                        AstPtr h = nullptr)
{
    return makeWithChildren(AstKind::Print, std::move(a), std::move(b), std::move(c),
                            std::move(d), std::move(e), std::move(f), std::move(g), std::move(h));
}

// Program → one Block holding the body of main.
inline AstPtr makeProgram(AstPtr body)
{
    AstPtr program = makeNode(AstKind::Program);
    add(*program, std::move(body));
    return program;
}
