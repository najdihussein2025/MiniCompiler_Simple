// CppGenerator.cpp
// Syntax-directed translation to C++: one rule per AST node kind. Where the source language
// and C++ disagree, the types found by semantic analysis decide what to write.

#include "CppGenerator.h"

using namespace codegen;

namespace {

// C++ operator precedence, lowest first. A sub-expression needs parentheses when its own
// operator binds less tightly than the place where it is used.
const int kTernary = 1;
const int kOr = 2;
const int kAnd = 3;
const int kEquality = 4;
const int kRelational = 5;
const int kShift = 6;          // << in a cout chain
const int kAdditive = 7;
const int kMultiplicative = 8;
const int kUnary = 9;
const int kPrimary = 10;

int binaryPrecedence(const std::string& op)
{
    if (op == "||") return kOr;
    if (op == "&&") return kAnd;
    if (op == "==" || op == "!=") return kEquality;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return kRelational;
    if (op == "+" || op == "-") return kAdditive;
    return kMultiplicative;
}

std::string wrap(const std::string& text, int precedence, int minimumPrecedence)
{
    return precedence < minimumPrecedence ? "(" + text + ")" : text;
}

std::string cppType(const std::string& type)
{
    return type == "string" ? "std::string" : type;
}

std::string defaultValue(const std::string& type)
{
    if (type == "bool")   return "false";
    if (type == "string") return "\"\"";
    if (type == "char")   return "'\\0'";
    if (type == "double") return "0.0";
    if (type == "float")  return "0.0f";
    return "0";
}

// C++ keywords a variable of another language could be called, and the names the generated
// program uses itself.
const std::set<std::string>& reservedNames()
{
    static const std::set<std::string> names = {
        "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break",
        "case", "catch", "char", "class", "compl", "const", "constexpr", "const_cast", "continue",
        "decltype", "default", "delete", "do", "double", "dynamic_cast", "else", "enum",
        "explicit", "export", "extern", "false", "float", "for", "friend", "goto", "if",
        "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "not", "not_eq",
        "nullptr", "operator", "or", "or_eq", "private", "protected", "public", "register",
        "reinterpret_cast", "return", "short", "signed", "sizeof", "static", "static_assert",
        "static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true",
        "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void",
        "volatile", "wchar_t", "while", "xor", "xor_eq", "main", "std",
        "floorDiv", "floorMod", "parseInt", "parseDouble", "readWord", "readInt", "readDouble",
        "readFloat", "readChar", "readBool", "readLine", "formatNumber", "formatFloat",
        "shortestDigits", "placeDecimalPoint", "scientific"};
    return names;
}

std::string octalEscape(unsigned char byte)
{
    std::string text = "\\";
    for (int shift = 6; shift >= 0; shift -= 3)
        text += static_cast<char>('0' + ((byte >> shift) & 7));
    return text;
}

std::string charLiteral(const std::string& value)
{
    const unsigned char byte = value.empty() ? 0 : static_cast<unsigned char>(value[0]);
    if (byte == '\'')
        return "'\\''";
    if (byte == '"')
        return "'\"'";
    return "'" + escapeText(std::string(1, static_cast<char>(byte)), '\'', octalEscape) + "'";
}

// The value of a constant int expression such as 2 or -1 (a range() step).
bool constantInt(const AstNode& node, long long& value)
{
    if (node.kind == AstKind::Unary && node.op == "-" && node.child(0)) {
        if (!constantInt(*node.child(0), value))
            return false;
        value = -value;
        return true;
    }
    if (node.kind != AstKind::Literal || node.type != "int")
        return false;
    value = std::stoll(literalValue(node));
    return true;
}

// ---- Helpers written into the generated program, only when it needs them. ----

const char* const kFloorHelpers =
    "// Python's // and % round toward minus infinity; C++'s / and % round toward zero.\n"
    "int floorDiv(int a, int b) {\n"
    "    int quotient = a / b;\n"
    "    if (a % b != 0 && (a < 0) != (b < 0)) {\n"
    "        quotient = quotient - 1;\n"
    "    }\n"
    "    return quotient;\n"
    "}\n\n"
    "int floorMod(int a, int b) {\n"
    "    int remainder = a % b;\n"
    "    if (remainder != 0 && (remainder < 0) != (b < 0)) {\n"
    "        remainder = remainder + b;\n"
    "    }\n"
    "    return remainder;\n"
    "}\n";

const char* const kParseHelpers =
    "// int(s) / Integer.parseInt(s) / int.Parse(s): the text without its surrounding blanks.\n"
    "std::string trimmed(const std::string& text) {\n"
    "    std::size_t first = text.find_first_not_of(\" \\t\\r\\n\");\n"
    "    std::size_t last = text.find_last_not_of(\" \\t\\r\\n\");\n"
    "    return first == std::string::npos ? \"\" : text.substr(first, last - first + 1);\n"
    "}\n\n"
    "int parseInt(const std::string& text) {\n"
    "    return std::stoi(trimmed(text));\n"
    "}\n\n"
    "double parseDouble(const std::string& text) {\n"
    "    return std::stod(trimmed(text));\n"
    "}\n";

const char* const kReadHelpers =
    "// Reading one word at a time, like Java's Scanner: nextInt(), nextDouble(), next().\n"
    "std::string readWord() {\n"
    "    std::string word;\n"
    "    std::cin >> word;\n"
    "    return word;\n"
    "}\n\n"
    "int readInt() {\n"
    "    int value = 0;\n"
    "    std::cin >> value;\n"
    "    return value;\n"
    "}\n\n"
    "double readDouble() {\n"
    "    double value = 0;\n"
    "    std::cin >> value;\n"
    "    return value;\n"
    "}\n\n"
    "float readFloat() {\n"
    "    float value = 0;\n"
    "    std::cin >> value;\n"
    "    return value;\n"
    "}\n\n"
    "char readChar() {\n"
    "    char value = '\\0';\n"
    "    std::cin >> value;\n"
    "    return value;\n"
    "}\n\n"
    "bool readBool() {\n"
    "    int value = 0;\n"
    "    std::cin >> value;\n"
    "    return value != 0;\n"
    "}\n";

const char* const kReadLineHelper =
    "// Reading a whole line, like Python's input() or C#'s Console.ReadLine().\n"
    "std::string readLine(const std::string& prompt = \"\") {\n"
    "    std::cout << prompt << std::flush;\n"
    "    std::string text;\n"
    "    std::getline(std::cin, text);\n"
    "    if (!text.empty() && text.back() == '\\r') {\n"
    "        text.pop_back();\n"
    "    }\n"
    "    return text;\n"
    "}\n";

// The shortest digits that read back as the same number, and where the decimal point goes.
// Java, C# and Python all print a double with "the fewest digits that identify it"; they only
// differ in when they switch to scientific notation and how they write it.
const char* const kDigitHelpers =
    "// The fewest significant digits that read back as exactly `value` (value > 0), found by\n"
    "// trying 1, 2, 3, ... digits. `exponent` is the power of ten of the first digit.\n"
    "void shortestDigits(double value, bool isFloat, std::string& digits, int& exponent) {\n"
    "    char buffer[64];\n"
    "    for (int precision = 0; precision <= 17; precision = precision + 1) {\n"
    "        std::snprintf(buffer, sizeof buffer, \"%.*e\", precision, value);\n"
    "        bool same = isFloat ? std::strtof(buffer, nullptr) == static_cast<float>(value)\n"
    "                            : std::strtod(buffer, nullptr) == value;\n"
    "        if (same) {\n"
    "            break;\n"
    "        }\n"
    "    }\n"
    "    std::string text = buffer;\n"
    "    std::size_t e = text.find('e');\n"
    "    digits = text.substr(0, 1) + (e > 1 ? text.substr(2, e - 2) : \"\");\n"
    "    exponent = std::atoi(text.c_str() + e + 1);\n"
    "    while (digits.size() > 1 && digits.back() == '0') {\n"
    "        digits.pop_back();\n"
    "    }\n"
    "}\n\n"
    "// \"1234\" with exponent 1 is \"12.34\"; pointZero writes \"12.0\" rather than \"12\".\n"
    "std::string placeDecimalPoint(const std::string& digits, int exponent, bool pointZero) {\n"
    "    std::string whole;\n"
    "    std::string fraction;\n"
    "    if (exponent >= 0) {\n"
    "        whole = digits.substr(0, std::min(digits.size(), static_cast<std::size_t>(exponent + 1)));\n"
    "        whole.append(exponent + 1 - whole.size(), '0');\n"
    "        if (digits.size() > static_cast<std::size_t>(exponent + 1)) {\n"
    "            fraction = digits.substr(exponent + 1);\n"
    "        }\n"
    "    } else {\n"
    "        whole = \"0\";\n"
    "        fraction = std::string(-exponent - 1, '0') + digits;\n"
    "    }\n"
    "    if (fraction.empty()) {\n"
    "        return pointZero ? whole + \".0\" : whole;\n"
    "    }\n"
    "    return whole + \".\" + fraction;\n"
    "}\n\n"
    "// \"1234\" with exponent 7: \"1.234\" + marker + exponent (\"1.234E7\", \"1.234e+07\", ...).\n"
    "std::string scientific(const std::string& digits, int exponent, bool pointZero,\n"
    "                       const std::string& marker, bool plusSign, int exponentDigits) {\n"
    "    std::string text = digits.substr(0, 1);\n"
    "    if (digits.size() > 1) {\n"
    "        text += \".\" + digits.substr(1);\n"
    "    } else if (pointZero) {\n"
    "        text += \".0\";\n"
    "    }\n"
    "    std::string power = std::to_string(exponent < 0 ? -exponent : exponent);\n"
    "    power.insert(0, exponentDigits > static_cast<int>(power.size()) ? exponentDigits - power.size() : 0, '0');\n"
    "    return text + marker + (exponent < 0 ? \"-\" : (plusSign ? \"+\" : \"\")) + power;\n"
    "}\n";

const char* const kJavaFormat =
    "// Java prints a double (or float) with the fewest digits that identify it, in plain\n"
    "// notation from 0.001 to 10^7 (\"10.0\", \"0.25\"), otherwise as \"1.0E7\".\n"
    "std::string formatJava(double value, bool isFloat) {\n"
    "    if (std::isnan(value)) {\n"
    "        return \"NaN\";\n"
    "    }\n"
    "    if (std::isinf(value)) {\n"
    "        return value > 0 ? \"Infinity\" : \"-Infinity\";\n"
    "    }\n"
    "    if (value == 0) {\n"
    "        return std::signbit(value) ? \"-0.0\" : \"0.0\";\n"
    "    }\n"
    "    std::string digits;\n"
    "    int exponent = 0;\n"
    "    shortestDigits(std::fabs(value), isFloat, digits, exponent);\n"
    "    std::string sign = value < 0 ? \"-\" : \"\";\n"
    "    if (exponent >= -3 && exponent < 7) {\n"
    "        return sign + placeDecimalPoint(digits, exponent, true);\n"
    "    }\n"
    "    return sign + scientific(digits, exponent, true, \"E\", false, 1);\n"
    "}\n\n"
    "std::string formatNumber(double value) {\n"
    "    return formatJava(value, false);\n"
    "}\n\n"
    "std::string formatFloat(float value) {\n"
    "    return formatJava(value, true);\n"
    "}\n";

const char* const kCSharpFormat =
    "// C# prints a double (or float) with the fewest digits that identify it, without \".0\",\n"
    "// in plain notation for exponents -4 to 16 (-4 to 8 for a float), otherwise as \"1E+17\".\n"
    "std::string formatCSharp(double value, bool isFloat) {\n"
    "    if (std::isnan(value)) {\n"
    "        return \"NaN\";\n"
    "    }\n"
    "    if (std::isinf(value)) {\n"
    "        return value > 0 ? \"Infinity\" : \"-Infinity\";\n"
    "    }\n"
    "    if (value == 0) {\n"
    "        return std::signbit(value) ? \"-0\" : \"0\";\n"
    "    }\n"
    "    std::string digits;\n"
    "    int exponent = 0;\n"
    "    shortestDigits(std::fabs(value), isFloat, digits, exponent);\n"
    "    std::string sign = value < 0 ? \"-\" : \"\";\n"
    "    if (exponent >= -4 && exponent < (isFloat ? 9 : 17)) {\n"
    "        return sign + placeDecimalPoint(digits, exponent, false);\n"
    "    }\n"
    "    return sign + scientific(digits, exponent, false, \"E\", true, 2);\n"
    "}\n\n"
    "std::string formatNumber(double value) {\n"
    "    return formatCSharp(value, false);\n"
    "}\n\n"
    "std::string formatFloat(float value) {\n"
    "    return formatCSharp(value, true);\n"
    "}\n";

const char* const kPythonFormat =
    "// Python prints a float with the fewest digits that identify it, in plain notation for\n"
    "// exponents -4 to 15 (\"10.0\", \"0.0001\"), otherwise as \"1e+16\".\n"
    "std::string formatNumber(double value) {\n"
    "    if (std::isnan(value)) {\n"
    "        return \"nan\";\n"
    "    }\n"
    "    if (std::isinf(value)) {\n"
    "        return value > 0 ? \"inf\" : \"-inf\";\n"
    "    }\n"
    "    if (value == 0) {\n"
    "        return std::signbit(value) ? \"-0.0\" : \"0.0\";\n"
    "    }\n"
    "    std::string digits;\n"
    "    int exponent = 0;\n"
    "    shortestDigits(std::fabs(value), false, digits, exponent);\n"
    "    std::string sign = value < 0 ? \"-\" : \"\";\n"
    "    if (exponent >= -4 && exponent < 16) {\n"
    "        return sign + placeDecimalPoint(digits, exponent, true);\n"
    "    }\n"
    "    return sign + scientific(digits, exponent, false, \"e\", true, 2);\n"
    "}\n";

} // namespace

std::string CppGenerator::generate(const AstNode& program, const GenerationContext& generationContext,
                                   std::vector<Diagnostic>& diagnosticsOut)
{
    context = generationContext;
    diagnostics = &diagnosticsOut;
    names = LocalNames(LocalNames::Policy::Allow, reservedNames());
    helpers.clear();
    body.clear();

    indentLevel = 1;
    names.enterScope();
    emitStatements(mainBody(program));
    names.exitScope();

    std::string code = "#include <iostream>\n#include <string>\n";
    if (helpers.count("format") || helpers.count("floor"))
        code += "#include <cmath>\n";
    if (helpers.count("format"))
        code += "#include <algorithm>\n#include <cstdio>\n#include <cstdlib>\n";
    code += "\n";
    code += helperCode();
    code += "int main() {\n";
    code += body;
    code += "    return 0;\n";
    code += "}\n";
    return code;
}

std::string CppGenerator::helperCode() const
{
    std::string code;
    auto add = [&code](const char* text) {
        code += text;
        code += "\n";
    };
    if (helpers.count("floor"))
        add(kFloorHelpers);
    if (helpers.count("parse"))
        add(kParseHelpers);
    if (helpers.count("read"))
        add(kReadHelpers);
    if (helpers.count("readLine"))
        add(kReadLineHelper);
    if (helpers.count("format")) {
        add(kDigitHelpers);
        if (context.source == Language::Java)
            add(kJavaFormat);
        else if (context.source == Language::CSharp)
            add(kCSharpFormat);
        else
            add(kPythonFormat);
    }
    return code;
}

void CppGenerator::emitStatements(const AstNode& block)
{
    const size_t count = block.children.size();
    for (size_t i = 0; i < count; ++i) {
        const AstNode& statement = *block.children[i];
        // main ends with "return 0;" anyway.
        if (i + 1 == count && isReturnZero(statement))
            continue;
        emitStatement(statement);
    }
}

void CppGenerator::emitStatement(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Block:
        line("{");
        emitBody(&node);
        line("}");
        break;
    case AstKind::VarDecl:
    case AstKind::Assign:   line(simpleStatementText(node) + ";"); break;
    case AstKind::If:       emitIf(node, "if"); break;
    case AstKind::While:
        line("while (" + asBoolean(*node.child(0)).text + ") {");
        emitBody(node.child(1));
        line("}");
        break;
    case AstKind::For:      emitFor(node); break;
    case AstKind::ForRange: emitForRange(node); break;
    case AstKind::Print:    emitPrint(node); break;
    case AstKind::Read:     emitRead(node); break;
    case AstKind::Return:   emitReturn(node); break;
    default:
        break;
    }
}

void CppGenerator::emitBody(const AstNode* bodyNode)
{
    if (bodyNode == nullptr)
        return;
    ++indentLevel;
    names.enterScope();
    if (bodyNode->kind == AstKind::Block) {
        for (const auto& statement : bodyNode->children)
            emitStatement(*statement);
    } else {
        emitStatement(*bodyNode);
    }
    names.exitScope();
    --indentLevel;
}

void CppGenerator::emitIf(const AstNode& node, const std::string& prefix)
{
    line(prefix + " (" + asBoolean(*node.child(0)).text + ") {");
    emitBody(node.child(1));
    const AstNode* elseStatement = node.child(2);
    if (elseStatement == nullptr) {
        line("}");
    } else if (elseStatement->kind == AstKind::If) {
        emitIf(*elseStatement, "} else if");
    } else {
        line("} else {");
        emitBody(elseStatement);
        line("}");
    }
}

void CppGenerator::emitFor(const AstNode& node)
{
    names.enterScope();
    const std::string init = node.child(0) ? simpleStatementText(*node.child(0)) : "";
    const std::string test = asBoolean(*node.child(1)).text;
    const std::string update = node.child(2) ? simpleStatementText(*node.child(2)) : "";
    line("for (" + init + "; " + test + "; " + update + ") {");
    emitBody(node.child(3));
    line("}");
    names.exitScope();
}

// Python's "for i in range(a, b, s)" computes the range once and then gives i each value in
// turn, whatever the body does to i or to b. A hidden counter does exactly that; i is
// assigned from it at the start of every turn and keeps the last value after the loop.
void CppGenerator::emitForRange(const AstNode& node)
{
    const std::string variable = names.targetName(node.name);
    long long step = 1;
    constantInt(*node.child(2), step);

    line("{");
    ++indentLevel;
    names.enterScope();
    std::string stop = expression(*node.child(1)).text;
    if (node.child(1)->kind != AstKind::Literal) {
        const std::string stopName = names.declare(node.name + "_stop", "int");
        line("int " + stopName + " = " + stop + ";");
        stop = stopName;
    }
    const std::string start = expression(*node.child(0)).text;
    const std::string counter = names.declare(node.name + "_next", "int");
    line("for (int " + counter + " = " + start + "; " + counter + (step > 0 ? " < " : " > ") +
         stop + "; " + counter + " += " + std::to_string(step) + ") {");
    ++indentLevel;
    line(variable + " = " + counter + ";");
    --indentLevel;
    emitBody(node.child(3));
    line("}");
    names.exitScope();
    --indentLevel;
    line("}");
}

void CppGenerator::emitPrint(const AstNode& node)
{
    std::string text = "std::cout";
    for (const auto& item : node.children)
        text += " << " + (item->kind == AstKind::Endl ? std::string("\"\\n\"") : printItem(*item));
    if (node.children.empty())
        text += " << \"\"";
    line(text + ";");
}

std::string CppGenerator::printItem(const AstNode& node)
{
    // Booleans and real numbers are printed the way the source language prints them.
    if (context.source != Language::Cpp && (node.type == "bool" || isFloating(node.type)))
        return textOf(node).text;
    const Expr value = expression(node);
    // In a cout chain, << binds more tightly than comparisons, && and ||.
    return wrap(value.text, value.precedence, kShift + 1);
}

void CppGenerator::emitRead(const AstNode& node)
{
    std::string text = "std::cin";
    for (const auto& target : node.children)
        text += " >> " + names.targetName(target->name);
    line(text + ";");
}

void CppGenerator::emitReturn(const AstNode& node)
{
    const AstNode* value = node.child(0);
    if (value == nullptr) {
        line("return 0;");
        return;
    }
    line("return " + convertedTo(*value, "int").text + ";");
}

std::string CppGenerator::simpleStatementText(const AstNode& node)
{
    return node.kind == AstKind::VarDecl ? declarationText(node) : assignmentText(node);
}

std::string CppGenerator::declarationText(const AstNode& node)
{
    const AstNode* initializer = node.child(0);
    const std::string value = initializer != nullptr ? convertedTo(*initializer, node.dataType).text
                                                     : defaultValue(node.dataType);
    const std::string name = names.declare(node.name, node.dataType);
    return cppType(node.dataType) + " " + name + " = " + value;
}

std::string CppGenerator::assignmentText(const AstNode& node)
{
    const std::string name = names.targetName(node.name);
    if (node.op == "++" || node.op == "--")
        return name + node.op;
    const AstNode* value = node.child(0);
    if (value == nullptr)
        return name;
    const std::string targetType = names.typeOf(node.name);
    if (node.op == "=" && !compoundFromSource(node, targetType).empty())
        return name + " " + compoundFromSource(node, targetType) + " " +
               expression(*value->child(1)).text;
    if (node.op == "=")
        return name + " = " + convertedTo(*value, targetType).text;
    // Java and C# let `text += 5` append "5"; C++ needs the number as text first.
    if (targetType == "string" && value->type != "string")
        return name + " += " + textOf(*value).text;
    return name + " " + node.op + " " + expression(*value).text;
}

CppGenerator::Expr CppGenerator::expression(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Literal:    return literal(node);
    case AstKind::Variable:   return {names.targetName(node.name), kPrimary};
    case AstKind::Binary:     return binary(node);
    case AstKind::Unary:      return unary(node);
    case AstKind::Cast:       return cast(node);
    case AstKind::InputToken: return inputToken(node);
    case AstKind::InputLine:  return inputLine(node);
    default:                  return {"", kPrimary};
    }
}

CppGenerator::Expr CppGenerator::literal(const AstNode& node)
{
    const std::string value = literalValue(node);
    if (node.type == "string")
        return {"\"" + escapeText(value, '"', octalEscape) + "\"", kPrimary};
    if (node.type == "char")
        return {charLiteral(value), kPrimary};
    if (node.type == "bool")
        return {value == "true" ? "true" : "false", kPrimary};
    if (node.type == "float")
        return {value + "f", kPrimary};
    return {value, kPrimary};
}

CppGenerator::Expr CppGenerator::asStdString(const AstNode& node)
{
    const Expr value = expression(node);
    // "ab" alone is an array of chars in C++; std::string("ab") is a real string.
    if (node.kind == AstKind::Literal)
        return {"std::string(" + value.text + ")", kPrimary};
    return value;
}

// The text the SOURCE language would produce for this value (when printing it, joining it to
// a string, or converting it with str(x) / String.valueOf(x) / x.ToString()).
CppGenerator::Expr CppGenerator::textOf(const AstNode& node)
{
    const std::string& type = node.type;
    if (type == "string")
        return asStdString(node);
    const Expr value = expression(node);
    if (type == "char")
        return {"std::string(1, " + value.text + ")", kPrimary};
    if (type == "int")
        return {"std::to_string(" + value.text + ")", kPrimary};
    if (type == "bool") {
        return {"std::string(" + wrap(value.text, value.precedence, kTernary + 1) + " ? \"" +
                    printedTrue(context.source) + "\" : \"" + printedFalse(context.source) + "\")",
                kPrimary};
    }
    use("format");
    if (type == "float" && context.source != Language::Python)
        return {"formatFloat(" + value.text + ")", kPrimary};
    return {"formatNumber(" + value.text + ")", kPrimary};
}

CppGenerator::Expr CppGenerator::binary(const AstNode& node)
{
    const AstNode& left = *node.child(0);
    const AstNode& right = *node.child(1);
    const std::string& op = node.op;

    // Joining text: Java and C# turn the other side into text, C++ must be told to.
    if (op == "+" && node.type == "string") {
        const Expr leftText = textOf(left);
        const Expr rightText = right.type == "string" ? expression(right) : textOf(right);
        return {wrap(leftText.text, leftText.precedence, kAdditive) + " + " +
                    wrap(rightText.text, rightText.precedence, kAdditive + 1),
                kAdditive};
    }

    const Expr leftText = op == "&&" || op == "||" ? asBoolean(left) : expression(left);
    const Expr rightText = op == "&&" || op == "||" ? asBoolean(right) : expression(right);
    const bool integers = isIntegral(left.type) && isIntegral(right.type);

    if (op == "real/") {
        // Python's / always divides as real numbers: 7 / 2 is 3.5.
        if (integers)
            return {"static_cast<double>(" + leftText.text + ") / " +
                        wrap(rightText.text, rightText.precedence, kMultiplicative + 1),
                    kMultiplicative};
        return {wrap(leftText.text, leftText.precedence, kMultiplicative) + " / " +
                    wrap(rightText.text, rightText.precedence, kMultiplicative + 1),
                kMultiplicative};
    }
    if (op == "floor/" && integers) {
        use("floor");
        return {"floorDiv(" + leftText.text + ", " + rightText.text + ")", kPrimary};
    }
    if (op == "floor/") {
        use("floor");
        return {"std::floor(" + wrap(leftText.text, leftText.precedence, kMultiplicative) + " / " +
                    wrap(rightText.text, rightText.precedence, kMultiplicative + 1) + ")",
                kPrimary};
    }
    if (op == "floor%") {
        use("floor");
        return {"floorMod(" + leftText.text + ", " + rightText.text + ")", kPrimary};
    }

    // Two string literals compared: make one a std::string so the TEXT is compared.
    std::string leftCode = leftText.text;
    int leftPrecedence = leftText.precedence;
    if (left.type == "string" && left.kind == AstKind::Literal && right.kind == AstKind::Literal) {
        leftCode = "std::string(" + leftCode + ")";
        leftPrecedence = kPrimary;
    }
    const int precedence = binaryPrecedence(op);
    return {wrap(leftCode, leftPrecedence, precedence) + " " + op + " " +
                wrap(rightText.text, rightText.precedence, precedence + 1),
            precedence};
}

CppGenerator::Expr CppGenerator::unary(const AstNode& node)
{
    const AstNode& operandNode = *node.child(0);
    if (node.op == "!") {
        if (operandNode.type == "string") {
            // not s, in Python: s is empty.
            const Expr text = asStdString(operandNode);
            return {wrap(text.text, text.precedence, kPrimary) + ".empty()", kPrimary};
        }
        const Expr value = expression(operandNode);
        return {"!" + wrap(value.text, value.precedence, kUnary), kUnary};
    }
    const Expr value = expression(operandNode);
    const std::string operandText = wrap(value.text, value.precedence, kUnary);
    if (!operandText.empty() && operandText.front() == '-')
        return {"-(" + operandText + ")", kUnary};
    return {"-" + operandText, kUnary};
}

CppGenerator::Expr CppGenerator::cast(const AstNode& node)
{
    const AstNode& value = *node.child(0);
    const std::string& to = node.dataType;
    if (to == "string")
        return textOf(value);
    if (value.type == "string") {
        use("parse");
        const std::string text = expression(value).text;
        if (to == "int")
            return {"parseInt(" + text + ")", kPrimary};
        if (to == "float")
            return {"static_cast<float>(parseDouble(" + text + "))", kPrimary};
        return {"parseDouble(" + text + ")", kPrimary};
    }
    if (to == value.type)
        return expression(value);
    return {"static_cast<" + cppType(to) + ">(" + expression(value).text + ")", kPrimary};
}

CppGenerator::Expr CppGenerator::inputToken(const AstNode& node)
{
    use("read");
    const std::string& type = node.dataType;
    if (type == "int")    return {"readInt()", kPrimary};
    if (type == "double") return {"readDouble()", kPrimary};
    if (type == "float")  return {"readFloat()", kPrimary};
    if (type == "char")   return {"readChar()", kPrimary};
    if (type == "bool")   return {"readBool()", kPrimary};
    return {"readWord()", kPrimary};
}

CppGenerator::Expr CppGenerator::inputLine(const AstNode& node)
{
    use("readLine");
    const AstNode* prompt = node.child(0);
    if (prompt == nullptr)
        return {"readLine()", kPrimary};
    return {"readLine(" + expression(*prompt).text + ")", kPrimary};
}

// As a condition: bool as it is; a number is true when it is not zero (C++ does that by
// itself); a string, in Python, is true when it is not empty.
CppGenerator::Expr CppGenerator::asBoolean(const AstNode& node)
{
    if (node.type == "string") {
        const Expr text = asStdString(node);
        return {"!" + wrap(text.text, text.precedence, kPrimary) + ".empty()", kUnary};
    }
    return expression(node);
}

CppGenerator::Expr CppGenerator::convertedTo(const AstNode& node, const std::string& targetType)
{
    const std::string& valueType = node.type;
    if (targetType.empty() || targetType == valueType)
        return expression(node);
    if (targetType == "float" && valueType == "double" && node.kind == AstKind::Literal)
        return {literalValue(node) + "f", kPrimary};
    if ((targetType == "int" && isFloating(valueType)) || (targetType == "char" && valueType != "char") ||
        (targetType == "float" && valueType == "double"))
        return {"static_cast<" + targetType + ">(" + expression(node).text + ")", kPrimary};
    return expression(node);
}

void CppGenerator::line(const std::string& text)
{
    body += std::string(static_cast<size_t>(indentLevel) * 4, ' ') + text + "\n";
}
