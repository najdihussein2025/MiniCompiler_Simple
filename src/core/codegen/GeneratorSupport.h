// GeneratorSupport.h
// Pieces every code generator needs: type predicates, the decoded value of a literal, and the
// bookkeeping of local variable names (the target may forbid a name the source allows, such
// as a Java keyword, or a variable that hides another one).
#pragma once

#include "../Language.h"
#include "../parser/Ast.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace codegen {

bool isNumeric(const std::string& type);     // int float double char
bool isFloating(const std::string& type);    // float double
bool isIntegral(const std::string& type);    // int char

// True when the expression reads at least one variable (otherwise its value is fixed).
bool mentionsVariable(const AstNode& node);
// True when the expression reads input (calling it twice would read twice).
bool readsInput(const AstNode& node);

// The statements of the program's main body.
const AstNode& mainBody(const AstNode& program);

// `return 0;` as the last statement of main: dropped where main returns nothing.
bool isReturnZero(const AstNode& node);

// A literal's value as decoded by semantic analysis (see Literals.h).
std::string literalValue(const AstNode& literal);

// "+=", "-=" or "*=" when an assignment `x = x op e` was written `x op= e` in the source (the
// Python frontend keeps the original operator) and writing it back that way keeps the same
// meaning in a C-family target: same types on both sides, no conversion. "" otherwise.
std::string compoundFromSource(const AstNode& assignment, const std::string& variableType);

// How a language spells true and false when it prints them ("1"/"0" for C++).
std::string printedTrue(Language source);
std::string printedFalse(Language source);

// Local variable names in the generated program.
//   Allow           the target accepts an inner variable with the name of an outer one (C++)
//   RenameIfVisible an inner variable that would hide an outer one is renamed (Java, Python)
//   UniqueInProgram every declaration gets a name no other declaration of the program has
//                   (C#, which also refuses `{ int x; } int x;`)
// A name in `reserved` (a keyword of the target, a helper's name) is always renamed.
class LocalNames {
public:
    enum class Policy { Allow, RenameIfVisible, UniqueInProgram };

    struct Local {
        std::string targetName;
        std::string type;
    };

    LocalNames(Policy policy, std::set<std::string> reserved);

    void enterScope();
    void exitScope();
    // Declares `sourceName` in the current scope; returns the name to write in the target.
    std::string declare(const std::string& sourceName, const std::string& type);
    const Local* find(const std::string& sourceName) const;
    std::string targetName(const std::string& sourceName) const;
    std::string typeOf(const std::string& sourceName) const;

private:
    bool taken(const std::string& candidate) const;

    Policy policy;
    std::set<std::string> reserved;
    std::vector<std::map<std::string, Local>> scopes;
    std::set<std::string> everyName;   // every target name used so far (UniqueInProgram)
};

// The text of a string's bytes as an escaped literal body, for languages with C-like escapes.
// `escapeOther(byte)` writes a control character; printable ASCII and UTF-8 bytes stay as they
// are, and \n \t \r \\ and the quote are written with their usual escapes.
std::string escapeText(const std::string& bytes, char quote, std::string (*escapeOther)(unsigned char));

} // namespace codegen
