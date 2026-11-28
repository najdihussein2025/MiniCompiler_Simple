// ParserBase.h
// What every recursive-descent parser of the studio has in common, whatever its language:
//   - walking through the token list (current token, lookahead by FIRST sets),
//   - building the derivation (parse) tree, one node per rule call,
//   - reporting the first syntax error with a precise position,
//   - checking that the finished tree follows the grammar data.
// Each language's parser (Parser for C++, JavaParser, CSharpParser, PythonParser) derives
// from this class and adds one method per non-terminal of its own grammar.
#pragma once

#include "../Diagnostic.h"
#include "../lexer/Token.h"
#include "Ast.h"
#include "Grammar.h"
#include "ParseTree.h"

#include <memory>
#include <string>
#include <vector>

struct ParseResult {
    std::unique_ptr<ParseTreeNode> parseTree;      // may be partial when there is an error
    std::unique_ptr<AstNode> ast;                  // null on error
    bool ok = false;
};

class ParserBase {
public:
    ParserBase(const std::vector<Token>& tokens, const Grammar& grammar);
    virtual ~ParserBase() = default;

    ParseResult parse(std::vector<Diagnostic>& diagnostics);

protected:
    using AstPtr = std::unique_ptr<AstNode>;

    // The rule for the start symbol. It adds its node under `holder` like every other rule.
    virtual AstPtr parseStartSymbol(ParseTreeNode& holder) = 0;
    // What to say when tokens are left over after a complete program.
    virtual std::string endOfProgramDescription() const = 0;

    // Every rule function starts here: adds the rule's node under `parent`, or returns nullptr
    // when parsing must stop (after the first syntax error, or when the tree gets too deep).
    ParseTreeNode* openRule(ParseTreeNode& parent, const std::string& name);

    // Looking at the current token.
    const Token& current() const;
    const Token& previous() const;
    const Token& peek(size_t ahead) const;       // the token `ahead` places after current()
    std::string currentTerminal() const;
    static std::string terminalOf(const Token& token);
    bool at(const std::string& terminal) const;
    bool startsWith(const std::string& nonTerminal) const;
    bool hasFailed() const { return failed; }

    // Moving forward and reporting errors.
    void consume(ParseTreeNode& node);
    bool expect(const std::string& terminal, ParseTreeNode& node, const std::string& what);
    void syntaxError(const std::string& expected, bool missingAfterPrevious = false,
                     const std::string& hint = "");
    void reportError(const std::string& message, bool missingAfterPrevious);
    void warning(const Token& token, const std::string& message);

    // Terminals whose absence is noticed only at the next token (often on the next line):
    // the error then points just after the previous token. ";" and ")" by default.
    virtual bool reportedAfterPrevious(const std::string& terminal) const;

    // A recursive-descent parser uses one C++ call per level of the parse tree, and the call
    // stack is small (1 MB on Windows). Deeper programs are refused with a syntax error.
    static constexpr int MAX_TREE_DEPTH = 1500;

    const Grammar& grammar;

private:
    const std::vector<Token>& tokens;
    Token endOfInput;                  // returned by current() if the token list ends early
    size_t position = 0;
    std::vector<Diagnostic>* diagnostics = nullptr;
    bool failed = false;               // set by the first syntax error; parsing then unwinds
};

// Small helpers shared by the parsers when they build AST nodes.
namespace parsing {

const std::string& epsilon();
std::unique_ptr<AstNode> makeNode(AstKind kind, const Token& token);
std::unique_ptr<AstNode> variableNode(const Token& token);
// After a syntax error the sub-parsers return null. The AST is thrown away in that case, so a
// missing child is simply skipped; a finished AST therefore never contains null children.
void adopt(AstNode& parent, std::unique_ptr<AstNode> child);
void addEpsilon(ParseTreeNode& node);
// How a token is named inside an error message: "'x'", "end of input", ...
std::string describe(const Token& token);

} // namespace parsing
