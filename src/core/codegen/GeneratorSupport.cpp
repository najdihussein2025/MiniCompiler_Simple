// GeneratorSupport.cpp
// Helpers shared by the four code generators.
#include "GeneratorSupport.h"

namespace codegen {

bool isNumeric(const std::string& type)
{
    return type == "int" || type == "float" || type == "double" || type == "char";
}

bool isFloating(const std::string& type)
{
    return type == "float" || type == "double";
}

bool isIntegral(const std::string& type)
{
    return type == "int" || type == "char";
}

bool mentionsVariable(const AstNode& node)
{
    if (node.kind == AstKind::Variable)
        return true;
    for (const auto& child : node.children) {
        if (child && mentionsVariable(*child))
            return true;
    }
    return false;
}

bool readsInput(const AstNode& node)
{
    if (node.kind == AstKind::InputLine || node.kind == AstKind::InputToken)
        return true;
    for (const auto& child : node.children) {
        if (child && readsInput(*child))
            return true;
    }
    return false;
}

const AstNode& mainBody(const AstNode& program)
{
    if (program.children.size() == 1 && program.children[0]->kind == AstKind::Block)
        return *program.children[0];
    return program;
}

bool isReturnZero(const AstNode& node)
{
    if (node.kind != AstKind::Return)
        return false;
    const AstNode* value = node.child(0);
    return value == nullptr ||
           (value->kind == AstKind::Literal && literalValue(*value) == "0" && value->type == "int");
}

std::string literalValue(const AstNode& literal)
{
    if (!literal.text.empty() || literal.type == "string")
        return literal.text;
    return literal.value;
}

std::string compoundFromSource(const AstNode& assignment, const std::string& variableType)
{
    const std::string& written = assignment.value;
    if (written != "+=" && written != "-=" && written != "*=")
        return "";
    const AstNode* value = assignment.child(0);
    if (value == nullptr || value->kind != AstKind::Binary || value->op != written.substr(0, 1))
        return "";
    const AstNode* left = value->child(0);
    const AstNode* right = value->child(1);
    if (left == nullptr || right == nullptr || left->kind != AstKind::Variable ||
        left->name != assignment.name || value->type != variableType)
        return "";
    // x += e with a string x and a non-string e would need e turned into text first.
    if (variableType == "string" && right->type != "string")
        return "";
    return written;
}

std::string printedTrue(Language source)
{
    switch (source) {
    case Language::Cpp:  return "1";
    case Language::Java: return "true";
    default:             return "True";
    }
}

std::string printedFalse(Language source)
{
    switch (source) {
    case Language::Cpp:  return "0";
    case Language::Java: return "false";
    default:             return "False";
    }
}

LocalNames::LocalNames(Policy namePolicy, std::set<std::string> reservedNames)
    : policy(namePolicy), reserved(std::move(reservedNames))
{
}

void LocalNames::enterScope()
{
    scopes.emplace_back();
}

void LocalNames::exitScope()
{
    if (!scopes.empty())
        scopes.pop_back();
}

bool LocalNames::taken(const std::string& candidate) const
{
    if (reserved.count(candidate))
        return true;
    switch (policy) {
    case Policy::Allow:
        return !scopes.empty() && [&] {
            for (const auto& entry : scopes.back()) {
                if (entry.second.targetName == candidate)
                    return true;
            }
            return false;
        }();
    case Policy::RenameIfVisible:
        for (const auto& scope : scopes) {
            for (const auto& entry : scope) {
                if (entry.second.targetName == candidate)
                    return true;
            }
        }
        return false;
    case Policy::UniqueInProgram:
        return everyName.count(candidate) > 0;
    }
    return false;
}

std::string LocalNames::declare(const std::string& sourceName, const std::string& type)
{
    if (scopes.empty())
        enterScope();
    const std::string base = reserved.count(sourceName) ? sourceName + "_" : sourceName;
    std::string candidate = base;
    for (int suffix = 2; taken(candidate); ++suffix)
        candidate = base + "_" + std::to_string(suffix);
    scopes.back()[sourceName] = Local{candidate, type};
    everyName.insert(candidate);
    return candidate;
}

const LocalNames::Local* LocalNames::find(const std::string& sourceName) const
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
        const auto found = scope->find(sourceName);
        if (found != scope->end())
            return &found->second;
    }
    return nullptr;
}

std::string LocalNames::targetName(const std::string& sourceName) const
{
    const Local* local = find(sourceName);
    return local != nullptr ? local->targetName : sourceName;
}

std::string LocalNames::typeOf(const std::string& sourceName) const
{
    const Local* local = find(sourceName);
    return local != nullptr ? local->type : "";
}

std::string escapeText(const std::string& bytes, char quote,
                       std::string (*escapeOther)(unsigned char))
{
    std::string text;
    for (char c : bytes) {
        const unsigned char byte = static_cast<unsigned char>(c);
        if (c == '\n')
            text += "\\n";
        else if (c == '\t')
            text += "\\t";
        else if (c == '\r')
            text += "\\r";
        else if (c == '\\')
            text += "\\\\";
        else if (c == quote)
            text += std::string("\\") + quote;
        else if (byte < 32 || byte == 127)
            text += escapeOther(byte);
        else
            text += c;   // printable ASCII, or a byte of a UTF-8 character
    }
    return text;
}

} // namespace codegen
