// Ast.h
// Abstract syntax tree: a compact version of the parse tree that keeps only what matters for
// meaning. It is SHARED by the four source languages: each parser turns its own syntax into
// these node kinds, and semantic analysis and every code generator walk this one tree.
//
// Types are written the same way whatever the source language:
//     "int", "float", "double", "char", "bool", "string"
// (so a Java boolean and a Python bool are both "bool").
//
// Operators keep the C-family spelling ("&&", "||", "!", "/", "%", ...). Three extra operators
// exist because Python's arithmetic does not round the same way:
//     "/"      C-family division: int / int truncates toward zero, otherwise real division
//     "%"      C-family remainder: the sign follows the dividend (-7 % 2 == -1)
//     "real/"  Python "/": always real division (7 / 2 == 3.5)
//     "floor/" Python "//": rounds toward minus infinity (-7 // 2 == -4)
//     "floor%" Python "%": the sign follows the divisor (-7 % 2 == 1)
#pragma once

#include <memory>
#include <string>
#include <vector>

enum class AstKind {
    Program,     // children: statements of main's body (one Block child)
    Block,       // children: statements
    VarDecl,     // name = variable, dataType = declared type, children: [initializer] (optional)
    Assign,      // name = variable, op = "=", "+=", "-=", "*=", "/=", "++", "--", children: [value] (none for ++/--)
    If,          // children: [condition, thenStmt, elseStmt?]
    While,       // children: [condition, body]
    For,         // children: [init (VarDecl or Assign), condition, update (Assign), body]
    Print,       // children: values in order; an `endl` item is a child of kind Endl
    Endl,        // no children
    Read,        // children: Variable nodes, one per `>> x`
    Return,      // children: [value]
    Binary,      // op = operator, children: [left, right]
    Unary,       // op = "!" or "-", children: [operand]
    Literal,     // value = lexeme as written (quotes kept), dataType = literal type,
                 // text = the value it stands for (escapes decoded, numbers in decimal)
    Variable,    // name = variable
    Cast,        // dataType = target type, children: [value]. A conversion written in the
                 // source: (int) x, int(x), int.Parse(s), str(x), static_cast<double>(n), ...
    InputToken,  // dataType = type read. Reads the next whitespace-separated word from standard
                 // input and converts it (Java's Scanner.nextInt(), ...)
    InputLine,   // type string. Reads one whole line (Python input(), C# Console.ReadLine()).
                 // children: [prompt] (optional, printed first without a newline)
    ForRange     // Python "for v in range(a, b, s)". name = v, children: [start, stop, step, body]
};

struct AstNode {
    AstKind kind = AstKind::Program;
    std::string name;        // variables
    std::string op;          // operators
    std::string value;       // literals
    std::string dataType;    // declared type (VarDecl) or literal type (Literal)
    std::string text;        // Literal only: decoded value (see Literal above)
    std::string type;        // filled by SemanticAnalyzer for every expression node
    int line = 0;
    int column = 0;          // of the token the node comes from (operator, name, keyword, ...)
    std::vector<std::unique_ptr<AstNode>> children;

    AstNode* child(size_t index) const { return index < children.size() ? children[index].get() : nullptr; }
};

std::string astKindToString(AstKind kind);

// Indented text dump, e.g. for the CLI and for tests.
std::string astToString(const AstNode& node, int indent = 0);
