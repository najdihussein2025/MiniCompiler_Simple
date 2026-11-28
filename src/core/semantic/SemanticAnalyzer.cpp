// SemanticAnalyzer.cpp
// One walk over the AST. Statements are checked in source order while the symbol table follows
// the block structure (enter a scope at "{", leave it at "}"). Expressions are typed bottom-up:
// the type of an operator node is computed from the types of its children, as in an
// attribute grammar with a synthesized attribute "type".

#include "SemanticAnalyzer.h"

#include "../lexer/Escapes.h"
#include "Literals.h"

#include <algorithm>

namespace {

const std::string kErrorType = "error";   // type of an expression that could not be typed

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

bool isArithmeticOperator(const std::string& op)
{
    return op == "+" || op == "-" || op == "*" || op == "/" || op == "%";
}

bool isRelationalOperator(const std::string& op)
{
    return op == "<" || op == ">" || op == "<=" || op == ">=";
}

// "an int", "a string": keeps the error messages readable.
std::string withArticle(const std::string& type)
{
    return (type == "int" ? "an " : "a ") + type;
}

// Usual arithmetic conversions of C++ for our types: the "widest" operand wins,
// and anything smaller than int (char) is promoted to int first.
std::string numericResultType(const std::string& left, const std::string& right)
{
    if (left == "double" || right == "double")
        return "double";
    if (left == "float" || right == "float")
        return "float";
    return "int";
}

// The type of a literal follows from how it is written: 3 is an int, 3.0 is a double
// (C++ needs the suffix f for a float literal), 'a' is a char, "a" is a string.
std::string literalType(const AstNode& literal, Language language)
{
    // The other parsers record the literal's type themselves (a Python '...' is a string,
    // not a char; a Java 2.5f is a float). C++ reads it from the spelling.
    if (language != Language::Cpp && !literal.dataType.empty())
        return literal.dataType;
    const std::string& text = literal.value;
    if (text.empty())
        return literal.dataType.empty() ? kErrorType : literal.dataType;
    if (text.front() == '"')
        return "string";
    if (text.front() == '\'')
        return "char";
    if (text == "true" || text == "false")
        return "bool";
    if (text.find('.') != std::string::npos)
        return "double";
    if (text.front() >= '0' && text.front() <= '9')
        return "int";
    return literal.dataType.empty() ? kErrorType : literal.dataType;
}

const long long kLargestInt = 2147483647;

// A literal that starts with 0 (and has more digits) is octal, in C++ and in Java alike:
// 010 is eight.
bool isOctalLiteral(const std::string& digits)
{
    return digits.size() > 1 && digits[0] == '0';
}

// The value of an int literal, or kLargestInt + 1 for anything bigger than an int can hold.
long long intLiteralValue(const std::string& digits)
{
    const int base = isOctalLiteral(digits) ? 8 : 10;
    long long value = 0;
    for (char digit : digits) {
        value = value * base + (digit - '0');
        if (value > kLargestInt)
            return kLargestInt + 1;
    }
    return value;
}

// The value of an integer constant written as a literal, possibly negated (-5). Returns false
// for any other expression, whose value is only known when the program runs.
bool integerConstant(const AstNode& node, long long& value)
{
    if (node.kind == AstKind::Unary && node.op == "-" && node.child(0) != nullptr) {
        const bool known = integerConstant(*node.child(0), value);
        value = -value;
        return known;
    }
    if (node.kind != AstKind::Literal || node.type != "int")
        return false;
    value = intLiteralValue(node.value);
    return true;
}

bool isStringLiteral(const AstNode* node)
{
    return node != nullptr && node->kind == AstKind::Literal && node->type == "string";
}

// The Program node holds main's body as one Block child.
AstNode& mainBody(AstNode& program)
{
    if (program.children.size() == 1 && program.children[0]->kind == AstKind::Block)
        return *program.children[0];
    return program;
}

} // namespace

bool SemanticAnalyzer::analyze(AstNode& program, std::vector<Diagnostic>& diagnostics)
{
    table = SymbolTable();
    out = &diagnostics;
    foundError = false;
    warnedUninitialized.clear();
    hoisted.clear();
    statementDepth = 0;
    conditionDepth = 0;
    declaredHere.assign(1, {});
    declaredInside.assign(1, {});
    const size_t firstNew = diagnostics.size();

    // The body of main is scope depth 0; every nested block opens a deeper scope.
    table.enterScope();
    checkStatementList(mainBody(program));
    table.exitScope();
    reportUnusedVariables();
    if (!foundError)
        insertHoistedDeclarations(mainBody(program));

    // The "unused" warnings come last, after the whole program was seen: put every message
    // of this stage back in source order.
    auto earlier = [](const Diagnostic& a, const Diagnostic& b) {
        return a.line != b.line ? a.line < b.line : a.column < b.column;
    };
    std::stable_sort(diagnostics.begin() + static_cast<std::ptrdiff_t>(firstNew), diagnostics.end(),
                     earlier);
    return !foundError;
}

void SemanticAnalyzer::checkStatementList(AstNode& block)
{
    for (auto& statement : block.children)
        checkStatement(*statement);
}

void SemanticAnalyzer::checkStatement(AstNode& node)
{
    switch (node.kind) {
    case AstKind::Block:
        openScope();
        ++statementDepth;
        checkStatementList(node);
        --statementDepth;
        closeScope();
        break;
    case AstKind::VarDecl: checkDeclaration(node); break;
    case AstKind::Assign:  checkAssignment(node); break;
    case AstKind::If:
        checkCondition(node.child(0), "if");
        checkSubStatement(node.child(1));
        checkSubStatement(node.child(2));
        break;
    case AstKind::While:
        checkCondition(node.child(0), "while");
        checkSubStatement(node.child(1));
        break;
    case AstKind::For:     checkFor(node); break;
    case AstKind::ForRange: checkForRange(node); break;
    case AstKind::Print:   checkPrint(node); break;
    case AstKind::Read:    checkRead(node); break;
    case AstKind::Return:  checkReturn(node); break;
    default:
        break;   // expressions and Program never appear as statements
    }
}

// The body of if / while / for is a scope of its own even without braces:
// in C++ `if (c) int x = 1;` declares an x that disappears right after the statement.
void SemanticAnalyzer::checkSubStatement(AstNode* node)
{
    if (node == nullptr)
        return;
    if (node->kind == AstKind::Block) {
        checkStatement(*node);
        return;
    }
    openScope();
    ++statementDepth;
    checkStatement(*node);
    --statementDepth;
    closeScope();
}

void SemanticAnalyzer::openScope()
{
    if (language == Language::Python)
        return;
    table.enterScope();
    declaredHere.emplace_back();
    declaredInside.emplace_back();
}

void SemanticAnalyzer::closeScope()
{
    if (language == Language::Python)
        return;
    table.exitScope();
    if (declaredHere.size() < 2)
        return;
    std::set<std::string> names = declaredHere.back();
    names.insert(declaredInside.back().begin(), declaredInside.back().end());
    declaredHere.pop_back();
    declaredInside.pop_back();
    declaredInside.back().insert(names.begin(), names.end());
}

void SemanticAnalyzer::checkHiding(const AstNode& declaration)
{
    const std::string& name = declaration.name;
    if (language == Language::Java || language == Language::CSharp) {
        const Symbol* outer = table.lookup(name);
        if (outer != nullptr && outer->scopeDepth < table.depth()) {
            error(declaration, "'" + name + "' is already declared in an enclosing block (line " +
                                   std::to_string(outer->line) + "); " + targetName(language) +
                                   " does not let a variable hide another one");
        }
    }
    if (language == Language::CSharp && !declaredInside.empty() && declaredInside.back().count(name)) {
        error(declaration, "'" + name + "' is already used by a variable of an inner block above: "
                               "C# gives one name one meaning in the whole method (CS0136)");
    }
    if (!declaredHere.empty())
        declaredHere.back().insert(name);
}

std::string SemanticAnalyzer::typeName(const std::string& type) const
{
    if (language == Language::Java && type == "bool")
        return "boolean";
    if (language == Language::Java && type == "string")
        return "String";
    if (language == Language::Python && type == "double")
        return "float";
    if (language == Language::Python && type == "string")
        return "str";
    return type;
}

std::string SemanticAnalyzer::withArticleIn(const std::string& type) const
{
    const std::string name = typeName(type);
    return (name == "int" ? "an " : "a ") + name;
}

void SemanticAnalyzer::checkDeclaration(AstNode& node)
{
    // The initializer is checked before the name is declared, so it cannot refer to itself.
    AstNode* initializer = node.child(0);
    if (initializer != nullptr) {
        const std::string valueType = checkExpression(*initializer);
        checkValueFits(node.dataType, valueType, node);
        warnIfCharOutOfRange(node.dataType, *initializer);
    }

    checkHiding(node);
    Symbol symbol;
    symbol.name = node.name;
    symbol.type = node.dataType;
    symbol.line = node.line;
    symbol.column = node.column;
    symbol.initialized = initializer != nullptr;
    if (!table.declare(symbol)) {
        const Symbol* previous = table.lookup(node.name);
        error(node, "'" + node.name + "' is already declared in this scope (line " +
                         std::to_string(previous->line) + ")");
    }
}

void SemanticAnalyzer::checkAssignment(AstNode& node)
{
    // The right side is evaluated first, so in `x = x + 1` the x on the right is a read.
    std::string valueType;
    if (AstNode* value = node.child(0))
        valueType = checkExpression(*value);

    if (language == Language::Python && node.op == "=" && declareByAssignment(node, valueType))
        return;

    // Every operator except plain "=" also reads the old value of the variable.
    Symbol* target = node.op == "=" ? resolve(node) : readVariable(node);
    if (target == nullptr)
        return;
    target->initialized = true;
    const std::string targetType = target->type;

    if (node.op == "=") {
        checkValueFits(targetType, valueType, node);
        if (const AstNode* value = node.child(0))
            warnIfCharOutOfRange(targetType, *value);
    }
    else if (node.op == "++" || node.op == "--")
        checkIncrement(node, targetType);
    else
        checkCompoundAssignment(node, targetType, valueType);
}

void SemanticAnalyzer::checkCompoundAssignment(const AstNode& node, const std::string& targetType,
                                               const std::string& valueType)
{
    if (valueType == kErrorType)
        return;
    const std::string where = "'" + node.op + "'";

    // On strings only += exists, and it appends another string (or, in Java and C#, the text
    // of any value: s += 5 appends "5").
    if (targetType == "string") {
        const bool joinsAnything = language == Language::Java || language == Language::CSharp;
        if (node.op != "+=")
            error(node, "Operator " + where + " cannot be applied to string '" + node.name + "'");
        else if (valueType != "string" && !joinsAnything)
            error(node, "Operator '+=' on string '" + node.name + "' needs a string value, not " +
                             withArticle(valueType));
        return;
    }
    if (targetType == "bool") {
        error(node, "Operator " + where + " cannot be applied to bool '" + node.name + "'");
        return;
    }
    if (!isNumeric(valueType)) {
        error(node, "Cannot use " + withArticle(valueType) + " with " + where + " on '" +
                         node.name + "' of type " + targetType);
        return;
    }
    if (node.op == "%=" && (isFloating(targetType) || isFloating(valueType))) {
        error(node, "Operator '%=' needs integer operands, but got " +
                         withArticle(isFloating(targetType) ? targetType : valueType));
        return;
    }
    if (valueType == "bool" && language != Language::Cpp) {
        error(node, "Operator " + where + " cannot be applied to a " + typeName("bool"));
        return;
    }
    // C# keeps `x op= v` only when v converts to x's type without a cast.
    if (language == Language::CSharp && targetType == "char" && valueType != "char") {
        error(node, "C# cannot add " + withArticle(valueType) + " to char '" + node.name +
                        "' with " + where + " (write " + node.name + " = (char) (" + node.name + " " +
                        node.op.substr(0, 1) + " ...))");
        return;
    }
    // Java and C# convert the result of `x op= v` back to x's type silently.
    if (language == Language::Cpp)
        warnIfNarrowing(targetType, valueType, node);
}

void SemanticAnalyzer::checkIncrement(const AstNode& node, const std::string& targetType)
{
    if (!isNumeric(targetType))
        error(node, "Operator '" + node.op + "' cannot be applied to " + targetType + " '" +
                         node.name + "'");
}

void SemanticAnalyzer::checkCondition(AstNode* condition, const std::string& statementName)
{
    if (condition == nullptr)
        return;
    ++conditionDepth;
    const std::string type = checkExpression(*condition);
    --conditionDepth;
    if (type == kErrorType)
        return;
    switch (language) {
    case Language::Cpp:
        // C++ accepts a number as a condition (zero is false), but never a string.
        if (type == "string")
            error(*condition, "The condition of '" + statementName +
                                   "' must be bool or numeric, not string");
        break;
    case Language::Java:
    case Language::CSharp:
        if (type != "bool")
            error(*condition, "The condition of '" + statementName + "' must be " +
                                   withArticleIn("bool") + ", not " + withArticleIn(type) +
                                   " (write the comparison, e.g. n != 0)");
        break;
    case Language::Python:
        break;   // any value: 0, 0.0 and "" are false, everything else is true
    }
}

void SemanticAnalyzer::checkFor(AstNode& node)
{
    // The loop variable lives in its own scope around the loop, as in C++: it is visible in
    // the condition, the update and the body, but not after the loop.
    openScope();
    ++statementDepth;
    if (AstNode* init = node.child(0))
        checkStatement(*init);
    checkCondition(node.child(1), "for");
    if (AstNode* update = node.child(2))
        checkStatement(*update);

    // C++ also forbids redeclaring the loop variable in the outermost block of the body,
    // so that block shares the loop's scope instead of opening a new one.
    AstNode* loopBody = node.child(3);
    if (loopBody != nullptr && loopBody->kind == AstKind::Block)
        checkStatementList(*loopBody);
    else if (loopBody != nullptr)
        checkStatement(*loopBody);
    --statementDepth;
    closeScope();
}

// for v in range(start, stop, step): v is an int. range() is computed once, before the loop, and
// its step must be a non-zero constant so that the loop's direction is known.
void SemanticAnalyzer::checkForRange(AstNode& node)
{
    for (size_t i = 0; i < 3; ++i) {
        AstNode* bound = node.child(i);
        if (bound == nullptr)
            continue;
        const std::string type = checkExpression(*bound);
        if (type != kErrorType && type != "int")
            error(*bound, "range() needs int arguments, not " + withArticleIn(type));
    }
    long long step = 0;
    if (node.child(2) != nullptr && !integerConstant(*node.child(2), step))
        error(*node.child(2), "The step of range() must be a constant such as 2 or -1 in Python");
    else if (node.child(2) != nullptr && step == 0)
        error(*node.child(2), "The step of range() cannot be 0");

    if (Symbol* existing = table.lookup(node.name)) {
        if (existing->type != "int" && existing->type != kErrorType)
            error(node, "'" + node.name + "' is " + withArticleIn(existing->type) +
                            "; a range() loop would make it an int (Python variables keep one type)");
        existing->initialized = true;
    } else {
        Symbol symbol;
        symbol.name = node.name;
        symbol.type = "int";
        symbol.line = node.line;
        symbol.column = node.column;
        symbol.initialized = true;
        table.declare(symbol);
        hoisted.push_back({node.name, "int", node.line, node.column});
    }
    ++statementDepth;
    if (AstNode* loopBody = node.child(3)) {
        if (loopBody->kind == AstKind::Block)
            checkStatementList(*loopBody);
        else
            checkStatement(*loopBody);
    }
    --statementDepth;
}

void SemanticAnalyzer::checkPrint(AstNode& node)
{
    // cout can print a value of any type, so only the expressions themselves are checked.
    for (auto& item : node.children) {
        if (item->kind != AstKind::Endl)
            checkExpression(*item);
    }
}

void SemanticAnalyzer::checkRead(AstNode& node)
{
    // cin >> x gives x a value; it is a write, not a read, so x is not marked as used.
    for (auto& target : node.children) {
        Symbol* symbol = resolve(*target);
        if (symbol != nullptr)
            symbol->initialized = true;
        target->type = symbol != nullptr ? symbol->type : kErrorType;
    }
}

void SemanticAnalyzer::checkReturn(AstNode& node)
{
    AstNode* value = node.child(0);
    if (value == nullptr)
        return;
    // main returns an int (the exit code), so the value must be a number.
    const std::string type = checkExpression(*value);
    if (type == kErrorType)
        return;
    if (language == Language::Cpp) {
        if (!isNumeric(type))
            error(node, "main must return a numeric value, not " + withArticle(type));
        return;
    }
    // System.exit, Environment.Exit, int Main and sys.exit all take an int exit code.
    if (!isIntegral(type))
        error(node, "The exit code must be an int, not " + withArticleIn(type));
}

std::string SemanticAnalyzer::checkExpression(AstNode& node)
{
    std::string type;
    switch (node.kind) {
    case AstKind::Literal:
        type = literalType(node, language);
        checkLiteral(node, type);
        break;
    case AstKind::Variable: type = checkVariable(node); break;
    case AstKind::Unary:    type = checkUnary(node); break;
    case AstKind::Binary:   type = checkBinary(node); break;
    case AstKind::Cast:     type = checkCast(node); break;
    case AstKind::InputToken: type = node.dataType; break;
    case AstKind::InputLine: type = checkInputLine(node); break;
    default:                type = kErrorType; break;
    }
    node.type = type;
    return type;
}

// What the lexer cannot see in a literal: the value and the digits of an int, and the escape
// sequences of strings and chars. The decoded value is stored in node.text for the generators.
void SemanticAnalyzer::checkLiteral(AstNode& node, const std::string& type)
{
    if (type == "bool") {
        node.text = node.value == "true" || node.value == "True" ? "true" : "false";
        return;
    }
    if (type == "float" || type == "double") {
        node.text = decodeFloatLiteral(node.value).value;
        return;
    }
    if (type == "string" || type == "char") {
        const DecodedLiteral decoded = type == "string" ? decodeStringLiteral(language, node.value)
                                                        : decodeCharLiteral(language, node.value);
        node.text = decoded.value;
        if (!decoded.warning.empty())
            warning(node, decoded.warning);
        const std::string problem = language == Language::Cpp ? firstEscapeProblem(node.value)
                                                               : decoded.problem;
        if (!problem.empty())
            error(node, "Invalid literal " + node.value + ": " + problem);
        return;
    }
    if (type != "int")
        return;
    if (language != Language::Cpp) {
        const DecodedLiteral decoded = decodeIntLiteral(language, node.value);
        node.text = decoded.value;
        if (!decoded.problem.empty())
            error(node, decoded.problem);
        return;
    }
    node.text = std::to_string(intLiteralValue(node.value));
    const size_t badDigit = node.value.find_first_of("89");
    if (isOctalLiteral(node.value) && badDigit != std::string::npos) {
        error(node, "Invalid digit '" + node.value.substr(badDigit, 1) + "' in the octal number " +
                        node.value + " (a number that starts with 0 is octal: digits 0 to 7 only)");
        return;
    }
    if (intLiteralValue(node.value) > kLargestInt)
        error(node, "Integer literal " + node.value + " is too large for an int");
}

std::string SemanticAnalyzer::checkVariable(AstNode& node)
{
    const Symbol* symbol = readVariable(node);
    return symbol != nullptr ? symbol->type : kErrorType;
}

std::string SemanticAnalyzer::checkUnary(AstNode& node)
{
    AstNode* operandNode = node.child(0);
    const std::string operand = operandNode != nullptr ? checkExpression(*operandNode) : kErrorType;
    if (operand == kErrorType)
        return kErrorType;

    if (node.op == "!") {
        if (language == Language::Python)
            return "bool";   // not x: any value has a truth value
        if ((language == Language::Java || language == Language::CSharp) && operand != "bool") {
            error(node, "Operator '!' needs " + withArticleIn("bool") + ", not " +
                            withArticleIn(operand) + " (write the comparison, e.g. n == 0)");
            return kErrorType;
        }
        if (operand == "string") {
            error(node, "Operator '!' cannot be applied to a string");
            return kErrorType;
        }
        return "bool";
    }
    if (!isNumeric(operand)) {
        error(node, "Operator '-' cannot be applied to " + withArticle(operand));
        return kErrorType;
    }
    return operand == "char" ? "int" : operand;   // -c promotes the char to int first
}

std::string SemanticAnalyzer::checkBinary(AstNode& node)
{
    AstNode* leftNode = node.child(0);
    AstNode* rightNode = node.child(1);
    if (leftNode == nullptr || rightNode == nullptr)
        return kErrorType;

    const std::string left = checkExpression(*leftNode);
    const std::string right = checkExpression(*rightNode);
    // An operand that is already wrong has been reported; do not report the same mistake again.
    if (left == kErrorType || right == kErrorType)
        return kErrorType;

    if (node.op == "real/" || node.op == "floor/" || node.op == "floor%")
        return pythonDivisionType(node, left, right);
    if (isArithmeticOperator(node.op))
        return arithmeticType(node, left, right);
    if (node.op == "&&" || node.op == "||")
        return logicalType(node, left, right);
    return comparisonType(node, left, right);
}

std::string SemanticAnalyzer::arithmeticType(const AstNode& node, const std::string& left,
                                             const std::string& right)
{
    const std::string& op = node.op;
    if (left == "string" || right == "string") {
        if (op == "+" && left == "string" && right == "string")
            return joinedStringType(node);
        // Java and C#: if one side of + is a string, the other side is turned into text.
        if (op == "+" && (language == Language::Java || language == Language::CSharp))
            return "string";
        if (op == "+" && language == Language::Python) {
            error(node, "Operator '+' cannot join " + withArticleIn(left) + " and " +
                            withArticleIn(right) + " in Python (convert with str(...) first)");
            return kErrorType;
        }
        if (op == "+")
            error(node, "Operator '+' cannot join " + withArticle(left) + " and " +
                             withArticle(right) + " (in C++ '+' joins two strings, it does not "
                             "turn numbers into text)");
        else
            error(node, "Operator '" + op + "' cannot be applied to a string");
        return kErrorType;
    }
    if (left == "bool" || right == "bool") {
        error(node, "Operator '" + op + "' cannot be applied to " + withArticleIn("bool"));
        return kErrorType;
    }
    if (op == "%" && (isFloating(left) || isFloating(right))) {
        error(node, "Operator '%' needs integer operands, but got " +
                         withArticle(isFloating(left) ? left : right));
        return kErrorType;
    }
    return numericResultType(left, right);
}

// '+' joins two strings only when at least one side is a std::string. A literal such as "ab"
// is an array of chars in C++, and adding two arrays is not allowed (g++ rejects "a" + "b").
// Java, C# and Python join two literals without complaint.
std::string SemanticAnalyzer::joinedStringType(const AstNode& node)
{
    if (language == Language::Cpp && isStringLiteral(node.child(0)) && isStringLiteral(node.child(1))) {
        error(node, "Operator '+' cannot join two string literals (in C++ a literal is an array "
                    "of chars: write one literal, or start from a string variable)");
        return kErrorType;
    }
    return "string";
}

// Python's / always divides as real numbers; // and % round down. Python keeps % to
// integers, as the other languages of the studio do.
std::string SemanticAnalyzer::pythonDivisionType(const AstNode& node, const std::string& left,
                                                 const std::string& right)
{
    const std::string symbol = node.op == "real/" ? "/" : node.op == "floor/" ? "//" : "%";
    if (!isNumeric(left) || !isNumeric(right) || left == "char" || right == "char") {
        error(node, "Operator '" + symbol + "' cannot be applied to " +
                        withArticleIn(isNumeric(left) ? right : left));
        return kErrorType;
    }
    if (node.op == "real/")
        return "double";
    if (node.op == "floor%" && (isFloating(left) || isFloating(right))) {
        error(node, "Operator '%' needs int operands in Python, but got " +
                        withArticleIn(isFloating(left) ? left : right));
        return kErrorType;
    }
    return isFloating(left) || isFloating(right) ? "double" : "int";
}

std::string SemanticAnalyzer::comparisonType(const AstNode& node, const std::string& left,
                                             const std::string& right)
{
    const bool leftIsString = left == "string";
    const bool rightIsString = right == "string";
    if (leftIsString != rightIsString) {
        error(node, "Cannot compare " + withArticle(left) + " with " + withArticle(right) +
                         " using '" + node.op + "'");
        return kErrorType;
    }
    // Python orders text alphabetically; the C family subsets only compare it for equality.
    if (leftIsString && isRelationalOperator(node.op) && language != Language::Python) {
        error(node, "Strings can only be compared with == and !=, not '" + node.op + "'");
        return kErrorType;
    }
    // Java's == on two Strings asks "same object?", not "same text?": the answer depends on
    // how the strings were made, so no other language can reproduce it. (A comparison the
    // parser built from a.equals(b) is marked "equals".)
    if (leftIsString && language == Language::Java && node.value != "equals") {
        error(node, "In Java, '" + node.op + "' on two Strings compares object references, not "
                        "text: write a.equals(b) instead");
        return kErrorType;
    }
    if ((language == Language::Java || language == Language::CSharp) &&
        ((left == "bool") != (right == "bool"))) {
        error(node, "Cannot compare " + withArticleIn(left) + " with " + withArticleIn(right) +
                        " using '" + node.op + "'");
        return kErrorType;
    }
    return "bool";
}

std::string SemanticAnalyzer::logicalType(const AstNode& node, const std::string& left,
                                          const std::string& right)
{
    const std::string word = node.op == "&&" ? "and" : "or";
    if (language == Language::Java || language == Language::CSharp) {
        if (left != "bool" || right != "bool") {
            error(node, "Operator '" + node.op + "' needs " + withArticleIn("bool") + " on both "
                            "sides, not " + withArticleIn(left != "bool" ? left : right));
            return kErrorType;
        }
        return "bool";
    }
    if (language == Language::Python) {
        // Python's 'and' / 'or' give back one of the two values, not True or False. Only in a
        // condition, where just its truth matters, can such a mix be translated.
        if ((left != "bool" || right != "bool") && conditionDepth == 0) {
            error(node, "'" + word + "' between " + withArticleIn(left) + " and " +
                            withArticleIn(right) + " gives one of the two values in Python, not "
                            "True or False: compare them explicitly (e.g. n != 0)");
            return kErrorType;
        }
        return "bool";
    }
    if (left == "string" || right == "string") {
        error(node, "Operator '" + node.op + "' cannot be applied to a string");
        return kErrorType;
    }
    return "bool";   // numbers are accepted: zero is false, anything else is true
}

void SemanticAnalyzer::checkValueFits(const std::string& targetType, const std::string& valueType,
                                      const AstNode& where)
{
    const std::string& name = where.name;
    if (valueType.empty() || valueType == kErrorType || targetType == kErrorType)
        return;
    if (language != Language::Cpp && valueType != targetType) {
        const bool widening = (targetType == "double" && isNumeric(valueType)) ||
                              (targetType == "float" && (valueType == "int" || valueType == "char")) ||
                              (targetType == "int" && valueType == "char");
        // Java lets an int CONSTANT that fits go into a char (char c = 65;); C# never does.
        long long constant = 0;
        const AstNode* value = where.child(0);
        const bool charConstant = language == Language::Java && targetType == "char" &&
                                  valueType == "int" && value != nullptr &&
                                  integerConstant(*value, constant) && constant >= 0 &&
                                  constant <= 127;
        if (language == Language::Python) {
            error(where, "'" + name + "' holds " + withArticleIn(targetType) + "; it cannot "
                             "become " + withArticleIn(valueType) + " (Python variables keep "
                             "the type of their first value" +
                             (targetType == "double" && valueType == "int"
                                  ? ": write the number as 2.0, or use float(...))"
                                  : ")"));
            return;
        }
        if (!widening && !charConstant) {
            const bool numbers = isNumeric(targetType) && isNumeric(valueType);
            error(where, "Cannot assign " + withArticleIn(valueType) + " to '" + name +
                             "' of type " + typeName(targetType) +
                             (numbers ? " without a cast: write (" + targetType + ") ..." : ""));
        }
        return;
    }
    // Text and numbers never convert into each other implicitly. Numbers and bool do (as in C++).
    if ((targetType == "string") != (valueType == "string")) {
        error(where, "Cannot assign " + withArticle(valueType) + " to '" + name + "' of type " +
                    targetType);
        return;
    }
    warnIfNarrowing(targetType, valueType, where);
}

void SemanticAnalyzer::warnIfNarrowing(const std::string& targetType, const std::string& valueType,
                                       const AstNode& where)
{
    const std::string& name = where.name;
    if (isIntegral(targetType) && isFloating(valueType))
        warning(where, "Narrowing conversion from " + valueType + " to " + targetType + " in '" +
                      name + "' (the fractional part is lost)");
}

// A char is a signed byte in C++ (-128 to 127) but an unsigned 16-bit number in Java, so the two
// programs agree only on 0 to 127 (ASCII). A constant outside that range is flagged.
void SemanticAnalyzer::warnIfCharOutOfRange(const std::string& targetType, const AstNode& value)
{
    long long constant = 0;
    if (targetType != "char" || !integerConstant(value, constant) || (constant >= 0 && constant <= 127))
        return;
    warning(value, "The value " + std::to_string(constant) + " is outside 0 to 127, the range a "
                   "char has in both C++ and Java, so the two programs may behave differently");
}

Symbol* SemanticAnalyzer::resolve(const AstNode& reference)
{
    Symbol* symbol = table.lookup(reference.name);
    if (symbol == nullptr && language == Language::Python)
        error(reference, "'" + reference.name + "' is not defined (assign it a value before using it)");
    else if (symbol == nullptr)
        error(reference, "'" + reference.name + "' is not declared");
    return symbol;
}

// Python has no declarations: the first `x = value` declares x, with the value's type.
// At the top level that assignment simply becomes the declaration. Inside an if or a loop the
// variable is declared at the top of the program instead (hoisted), because Python variables
// belong to the whole program, not to the block: after `if c: x = 1`, x exists below the if.
// Returns false when x was already declared (then it is an ordinary assignment).
bool SemanticAnalyzer::declareByAssignment(AstNode& node, const std::string& valueType)
{
    if (table.lookup(node.name) != nullptr)
        return false;
    Symbol symbol;
    symbol.name = node.name;
    symbol.type = valueType.empty() ? kErrorType : valueType;
    symbol.line = node.line;
    symbol.column = node.column;
    symbol.initialized = true;
    table.declare(symbol);
    if (statementDepth == 0) {
        node.kind = AstKind::VarDecl;
        node.dataType = symbol.type;
    } else {
        hoisted.push_back({node.name, symbol.type, node.line, node.column});
    }
    return true;
}

void SemanticAnalyzer::insertHoistedDeclarations(AstNode& body)
{
    std::vector<std::unique_ptr<AstNode>> declarations;
    for (const Hoisted& variable : hoisted) {
        auto declaration = std::make_unique<AstNode>();
        declaration->kind = AstKind::VarDecl;
        declaration->name = variable.name;
        declaration->dataType = variable.type;
        declaration->line = variable.line;
        declaration->column = variable.column;
        declarations.push_back(std::move(declaration));
    }
    body.children.insert(body.children.begin(), std::make_move_iterator(declarations.begin()),
                         std::make_move_iterator(declarations.end()));
}

// Conversions written in the source: casts, parsing text, turning a value into text.
std::string SemanticAnalyzer::checkCast(AstNode& node)
{
    AstNode* valueNode = node.child(0);
    const std::string value = valueNode != nullptr ? checkExpression(*valueNode) : kErrorType;
    const std::string& to = node.dataType;
    if (value == kErrorType)
        return kErrorType;
    if (to == "string")
        return "string";   // str(x), String.valueOf(x), x.ToString(): any value has a text
    if (value == "string") {
        if (to == "char") {
            error(node, "A string cannot be cast to char");
            return kErrorType;
        }
        return to;          // int(s), Integer.parseInt(s), int.Parse(s): reads the number
    }
    // From here the value is a number, a char or a bool.
    if (node.op == "Parse") {
        error(node, typeName(to) + ".Parse needs a string, not " + withArticleIn(value));
        return kErrorType;
    }
    if (node.op == "Convert" && value != "string" && isFloating(value) && to == "int") {
        error(node, "Convert.ToInt32 rounds a " + value + " to the nearest even number; C# "
                    "keeps it for text only: write (int) to cut the fraction");
        return kErrorType;
    }
    if (value == "bool" && language != Language::Python) {
        error(node, "Cannot convert " + withArticleIn("bool") + " to " + typeName(to));
        return kErrorType;
    }
    if (language == Language::Python && to == "double" && value == "bool")
        return "double";
    return to;
}

// input(prompt) / Console.ReadLine() / scanner.nextLine(): a whole line of text.
std::string SemanticAnalyzer::checkInputLine(AstNode& node)
{
    if (AstNode* prompt = node.child(0)) {
        const std::string type = checkExpression(*prompt);
        if (type != kErrorType && type != "string")
            error(*prompt, "The prompt of input() must be a string, not " + withArticleIn(type));
    }
    return "string";
}

Symbol* SemanticAnalyzer::readVariable(const AstNode& reference)
{
    const std::string& name = reference.name;
    const AstNode& where = reference;
    Symbol* symbol = resolve(reference);
    if (symbol == nullptr)
        return nullptr;
    symbol->used = true;

    // Flow-insensitive check: no initializer, no assignment and no cin earlier in the source.
    // Java and C# refuse to compile such a read ("definite assignment"); C++ only warns.
    const auto key = std::make_pair(symbol->name, symbol->line);
    if (!symbol->initialized && warnedUninitialized.insert(key).second) {
        if (language == Language::Java || language == Language::CSharp)
            error(where, "'" + name + "' is used before it is assigned a value (" +
                             languageName(language) + " requires a value first)");
        else
            warning(where, "'" + name + "' is used before it is assigned a value");
    }
    return symbol;
}

void SemanticAnalyzer::reportUnusedVariables()
{
    for (const Symbol& symbol : table.allSymbols()) {
        if (!symbol.used)
            out->push_back(Diagnostic{Stage::Semantic, Severity::Warning, symbol.line, symbol.column,
                                      "'" + symbol.name + (language == Language::Python
                                                               ? "' is assigned but never used"
                                                               : "' is declared but never used")});
    }
}

void SemanticAnalyzer::error(const AstNode& where, const std::string& message)
{
    foundError = true;
    out->push_back(Diagnostic{Stage::Semantic, Severity::Error, where.line, where.column, message});
}

void SemanticAnalyzer::warning(const AstNode& where, const std::string& message)
{
    out->push_back(Diagnostic{Stage::Semantic, Severity::Warning, where.line, where.column, message});
}
