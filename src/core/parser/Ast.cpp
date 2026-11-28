// Ast.cpp
// Prints an abstract syntax tree as indented text (used by the tests).
#include "Ast.h"

namespace {

// The one-line description of a node: its kind plus the fields that kind uses,
// e.g. "VarDecl(int x)", "Assign(x +=)", "Binary(*)", "Literal(double 2.5)".
std::string describeNode(const AstNode& node)
{
    const std::string kind = astKindToString(node.kind);
    switch (node.kind) {
    case AstKind::VarDecl:  return kind + "(" + node.dataType + " " + node.name + ")";
    case AstKind::Assign:   return kind + "(" + node.name + " " + node.op + ")";
    case AstKind::Binary:
    case AstKind::Unary:    return kind + "(" + node.op + ")";
    case AstKind::Literal:  return kind + "(" + node.dataType + " " + node.value + ")";
    case AstKind::Variable: return kind + "(" + node.name + ")";
    case AstKind::Cast:
    case AstKind::InputToken: return kind + "(" + node.dataType + ")";
    case AstKind::ForRange: return kind + "(" + node.name + ")";
    default:                return kind;
    }
}

} // namespace

std::string astKindToString(AstKind kind)
{
    switch (kind) {
    case AstKind::Program:  return "Program";
    case AstKind::Block:    return "Block";
    case AstKind::VarDecl:  return "VarDecl";
    case AstKind::Assign:   return "Assign";
    case AstKind::If:       return "If";
    case AstKind::While:    return "While";
    case AstKind::For:      return "For";
    case AstKind::Print:    return "Print";
    case AstKind::Endl:     return "Endl";
    case AstKind::Read:     return "Read";
    case AstKind::Return:   return "Return";
    case AstKind::Binary:   return "Binary";
    case AstKind::Unary:    return "Unary";
    case AstKind::Literal:  return "Literal";
    case AstKind::Variable: return "Variable";
    case AstKind::Cast:     return "Cast";
    case AstKind::InputToken: return "InputToken";
    case AstKind::InputLine:  return "InputLine";
    case AstKind::ForRange: return "ForRange";
    }
    return "?";
}

// One node per line, children indented two spaces deeper than their parent. The type found
// by semantic analysis is appended after " : " once it is known.
std::string astToString(const AstNode& node, int indent)
{
    std::string text(static_cast<size_t>(indent) * 2, ' ');
    text += describeNode(node);
    if (!node.type.empty())
        text += " : " + node.type;
    text += "\n";
    for (const auto& child : node.children) {
        if (child)
            text += astToString(*child, indent + 1);
    }
    return text;
}
