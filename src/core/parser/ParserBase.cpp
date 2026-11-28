// ParserBase.cpp
// What every parser shares: reading tokens, building the parse tree, syntax errors, and
// checking the finished tree against the grammar's productions.
#include "ParserBase.h"

#include <algorithm>

namespace {

bool isEpsilonLeaf(const ParseTreeNode& node)
{
    return node.isTerminal && node.label == parsing::epsilon();
}

// Columns count characters, and a UTF-8 character such as 'é' takes several bytes: only the
// first byte of each character (not of the form 10xxxxxx) is counted.
int characterCount(const std::string& text)
{
    int count = 0;
    for (char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80)
            ++count;
    }
    return count;
}

// Fills in node.production for every interior node: the right side of a node is the list of
// its children (terminals by their grammar name), and it must be one of the grammar's
// productions. This also checks, on every compile, that the parser followed the grammar data.
// Returns the first node that matches no production, or nullptr when all of them match.
const ParseTreeNode* recordProductions(ParseTreeNode& node, const Grammar& grammar)
{
    if (node.isTerminal)
        return nullptr;
    std::vector<std::string> right;
    for (const auto& child : node.children) {
        if (!isEpsilonLeaf(*child))
            right.push_back(child->isTerminal ? child->terminal : child->label);
    }
    node.production = grammar.findProduction(node.label, right);
    if (node.production < 0)
        return &node;
    for (auto& child : node.children) {
        if (const ParseTreeNode* wrong = recordProductions(*child, grammar))
            return wrong;
    }
    return nullptr;
}

} // namespace

namespace parsing {

const std::string& epsilon()
{
    static const std::string symbol = "ε";
    return symbol;
}

std::unique_ptr<AstNode> makeNode(AstKind kind, const Token& token)
{
    auto node = std::make_unique<AstNode>();
    node->kind = kind;
    node->line = token.line;
    node->column = token.column;
    return node;
}

std::unique_ptr<AstNode> variableNode(const Token& token)
{
    auto variable = makeNode(AstKind::Variable, token);
    variable->name = token.lexeme;
    return variable;
}

void adopt(AstNode& parent, std::unique_ptr<AstNode> child)
{
    if (child)
        parent.children.push_back(std::move(child));
}

void addEpsilon(ParseTreeNode& node)
{
    node.addChild(epsilon(), true);
}

std::string describe(const Token& token)
{
    switch (token.type) {
    case TokenType::EndOfInput: return "end of input";
    case TokenType::Error:      return "the invalid text '" + token.lexeme + "'";
    case TokenType::Newline:    return "the end of the line";
    case TokenType::Indent:     return "an indented line";
    case TokenType::Dedent:     return "the end of the indented block";
    default:                    return "'" + token.lexeme + "'";
    }
}

} // namespace parsing

ParserBase::ParserBase(const std::vector<Token>& tokenList, const Grammar& grammarData)
    : grammar(grammarData), tokens(tokenList)
{
    endOfInput.type = TokenType::EndOfInput;
    if (!tokens.empty()) {
        endOfInput.line = tokens.back().line;
        endOfInput.column = tokens.back().column + static_cast<int>(tokens.back().lexeme.size());
    }
}

ParseResult ParserBase::parse(std::vector<Diagnostic>& diagnosticsOut)
{
    diagnostics = &diagnosticsOut;
    position = 0;
    failed = false;

    // The start rule adds its node under a temporary holder, like every other rule.
    ParseTreeNode holder;
    holder.depth = -1;
    AstPtr program = parseStartSymbol(holder);
    if (!failed && !at("$"))
        syntaxError(endOfProgramDescription());

    ParseResult result;
    if (!holder.children.empty())
        result.parseTree = std::move(holder.children.front());
    if (failed || !result.parseTree)
        return result;
    if (const ParseTreeNode* wrong = recordProductions(*result.parseTree, grammar)) {
        // Cannot happen unless a parseX function and the grammar data disagree.
        diagnosticsOut.push_back({Stage::Syntax, Severity::Error, wrong->line, 0,
                                  "Internal error: the parser built a '" + wrong->label +
                                      "' node that matches no production of the grammar"});
        return result;
    }
    result.ast = std::move(program);
    result.ok = true;
    return result;
}

// Looking at the current token.

const Token& ParserBase::current() const
{
    return position < tokens.size() ? tokens[position] : endOfInput;
}

const Token& ParserBase::previous() const
{
    if (position == 0 || position > tokens.size())
        return current();
    return tokens[position - 1];
}

const Token& ParserBase::peek(size_t ahead) const
{
    return position + ahead < tokens.size() ? tokens[position + ahead] : endOfInput;
}

// The name the grammar uses for a token: keywords, operators and separators are written as
// themselves, the other token classes by their class name. "$" is end of input.
std::string ParserBase::terminalOf(const Token& token)
{
    switch (token.type) {
    case TokenType::Keyword:
    case TokenType::Operator:
    case TokenType::Separator:     return token.lexeme;
    case TokenType::Identifier:    return "IDENTIFIER";
    case TokenType::IntLiteral:    return "INT_LITERAL";
    case TokenType::FloatLiteral:  return "FLOAT_LITERAL";
    case TokenType::StringLiteral: return "STRING_LITERAL";
    case TokenType::CharLiteral:   return "CHAR_LITERAL";
    case TokenType::Directive:     return "DIRECTIVE";
    case TokenType::Newline:       return "NEWLINE";
    case TokenType::Indent:        return "INDENT";
    case TokenType::Dedent:        return "DEDENT";
    case TokenType::EndOfInput:    return "$";
    case TokenType::Error:         return "";
    }
    return "";
}

std::string ParserBase::currentTerminal() const
{
    return terminalOf(current());
}

// Once an error has been reported nothing matches any more, so every rule takes its ε or
// error branch, consumes nothing, and the recursion unwinds quickly.
bool ParserBase::at(const std::string& terminal) const
{
    return !failed && currentTerminal() == terminal;
}

// The LL(1) decision: a rule can be chosen when the current token is in its FIRST set.
bool ParserBase::startsWith(const std::string& nonTerminal) const
{
    if (failed)
        return false;
    const auto& firstSets = grammar.firstSets();
    const auto entry = firstSets.find(nonTerminal);
    return entry != firstSets.end() && entry->second.count(currentTerminal()) > 0;
}

// Moving forward and reporting errors.

ParseTreeNode* ParserBase::openRule(ParseTreeNode& parent, const std::string& name)
{
    if (failed)
        return nullptr;
    if (parent.depth + 1 > MAX_TREE_DEPTH) {
        reportError("The program is too long or too deeply nested at " +
                        parsing::describe(current()) + ": its parse tree would be more than " +
                        std::to_string(MAX_TREE_DEPTH) +
                        " levels deep, and the parser makes one recursive call per level",
                    false);
        return nullptr;
    }
    return parent.addChild(name, false);
}

// The leaf keeps the lexeme the programmer wrote and the grammar terminal it stands for.
// INDENT, DEDENT and NEWLINE have no text of their own, so their leaf shows the terminal name.
void ParserBase::consume(ParseTreeNode& node)
{
    const Token& token = current();
    const std::string terminal = currentTerminal();
    const bool layout = token.type == TokenType::Newline || token.type == TokenType::Indent ||
                        token.type == TokenType::Dedent;
    node.addChild(layout ? terminal : token.lexeme, true, token.line)->terminal = terminal;
    if (position < tokens.size())
        ++position;
}

bool ParserBase::reportedAfterPrevious(const std::string& terminal) const
{
    return terminal == ";" || terminal == ")";
}

bool ParserBase::expect(const std::string& terminal, ParseTreeNode& node, const std::string& what)
{
    if (at(terminal)) {
        consume(node);
        return true;
    }
    syntaxError(what, reportedAfterPrevious(terminal));
    return false;
}

void ParserBase::syntaxError(const std::string& expected, bool missingAfterPrevious,
                             const std::string& hint)
{
    std::string message = "Expected " + expected + " but found " + parsing::describe(current());
    if (!hint.empty())
        message += " (" + hint + ")";
    reportError(message, missingAfterPrevious);
}

// Only the first error is reported: after it the parser no longer knows where it is in the
// grammar, so later messages would mostly be noise.
void ParserBase::reportError(const std::string& message, bool missingAfterPrevious)
{
    if (failed)
        return;
    failed = true;

    const Token& found = current();
    Diagnostic diagnostic;
    diagnostic.stage = Stage::Syntax;
    diagnostic.severity = Severity::Error;
    diagnostic.line = found.line;
    diagnostic.column = found.column;
    diagnostic.message = message;

    // A forgotten ';' or ')' is only noticed at the next token, often on the next line.
    // The mistake is really just after the previous token, so we point there. The same holds
    // for end of input, which has no visible position of its own.
    const Token& before = previous();
    const bool pointAfterPrevious = missingAfterPrevious || found.type == TokenType::EndOfInput;
    if (pointAfterPrevious && position > 0 && found.line > before.line) {
        diagnostic.line = before.line;
        diagnostic.column = before.column + characterCount(before.lexeme);
    }
    if (diagnostics)
        diagnostics->push_back(diagnostic);
}

void ParserBase::warning(const Token& token, const std::string& message)
{
    if (diagnostics)
        diagnostics->push_back({Stage::Syntax, Severity::Warning, token.line, token.column, message});
}
