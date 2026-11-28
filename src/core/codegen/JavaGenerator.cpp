// JavaGenerator.cpp
// Syntax-directed translation: every AST node kind has one rule that prints its Java form.
// The interesting part is where the two languages disagree. C++ silently converts between
// bool and numbers, lets an inner block reuse a name, and prints doubles in its own style;
// Java does none of that, so the generator uses the types found by semantic analysis to add
// the conversions, renames and helper calls that keep the program's meaning identical.

#include "JavaGenerator.h"

#include "../lexer/Escapes.h"
#include "GeneratorSupport.h"

#include <set>

namespace {

// Java operator precedence, lowest first. A sub-expression needs parentheses when its own
// operator binds less tightly than the place where it is used.
const int kTernary = 1;
const int kOr = 2;
const int kAnd = 3;
const int kEquality = 4;
const int kRelational = 5;
const int kAdditive = 6;
const int kMultiplicative = 7;
const int kUnary = 8;
const int kPrimary = 9;

const char* const kFormatNumberHelper =
    "    // C++ prints float and double like printf(\"%g\"): 6 significant digits, no trailing\n"
    "    // zeros, and scientific notation when the exponent is below -4 or at least 6.\n"
    "    private static String formatNumber(double value) {\n"
    "        if (Double.isNaN(value)) {\n"
    "            return \"nan\";\n"
    "        }\n"
    "        if (Double.isInfinite(value)) {\n"
    "            return value > 0 ? \"inf\" : \"-inf\";\n"
    "        }\n"
    "        if (value == 0) {\n"
    "            return 1 / value < 0 ? \"-0\" : \"0\";   // 1 / -0.0 is -Infinity\n"
    "        }\n"
    "        BigDecimal rounded = new BigDecimal(value).round(new MathContext(6, RoundingMode.HALF_EVEN));\n"
    "        rounded = rounded.stripTrailingZeros();\n"
    "        int exponent = rounded.precision() - rounded.scale() - 1;\n"
    "        if (exponent >= -4 && exponent < 6) {\n"
    "            return rounded.toPlainString();\n"
    "        }\n"
    "        String digits = rounded.unscaledValue().abs().toString();\n"
    "        String mantissa = digits.length() == 1 ? digits : digits.charAt(0) + \".\" + digits.substring(1);\n"
    "        String sign = value < 0 ? \"-\" : \"\";\n"
    "        int size = Math.abs(exponent);\n"
    "        return sign + mantissa + (exponent < 0 ? \"e-\" : \"e+\") + (size < 10 ? \"0\" : \"\") + size;\n"
    "    }\n";

// The shortest digits that read back as the same number, for the C# and Python styles.
const char* const kDigitHelpers =
    "    // The fewest significant digits that read back as exactly `value` (value > 0), and the\n"
    "    // power of ten of the first digit.\n"
    "    private static String[] shortestDigits(double value, boolean isFloat) {\n"
    "        String text = \"\";\n"
    "        for (int precision = 0; precision <= 16; precision++) {\n"
    "            text = String.format(Locale.ROOT, \"%.\" + precision + \"e\", value);\n"
    "            double back = Double.parseDouble(text);\n"
    "            if (isFloat ? (float) back == (float) value : back == value) {\n"
    "                break;\n"
    "            }\n"
    "        }\n"
    "        int e = text.indexOf('e');\n"
    "        String digits = text.substring(0, e).replace(\".\", \"\").replaceAll(\"0+$\", \"\");\n"
    "        return new String[] {digits.isEmpty() ? \"0\" : digits, text.substring(e + 1)};\n"
    "    }\n\n"
    "    // \"1234\" with exponent 1 is \"12.34\"; pointZero writes \"12.0\" rather than \"12\".\n"
    "    private static String placeDecimalPoint(String digits, int exponent, boolean pointZero) {\n"
    "        String whole;\n"
    "        String fraction;\n"
    "        if (exponent >= 0) {\n"
    "            StringBuilder padded = new StringBuilder(digits);\n"
    "            while (padded.length() < exponent + 1) {\n"
    "                padded.append('0');\n"
    "            }\n"
    "            whole = padded.substring(0, exponent + 1);\n"
    "            fraction = padded.substring(exponent + 1);\n"
    "        } else {\n"
    "            whole = \"0\";\n"
    "            fraction = \"0\".repeat(-exponent - 1) + digits;\n"
    "        }\n"
    "        if (fraction.isEmpty()) {\n"
    "            return pointZero ? whole + \".0\" : whole;\n"
    "        }\n"
    "        return whole + \".\" + fraction;\n"
    "    }\n\n"
    "    // \"1234\" with exponent 17 is \"1.234E+17\" (C#) or \"1.234e+17\" (Python).\n"
    "    private static String scientific(String digits, int exponent, String marker) {\n"
    "        String text = digits.length() > 1 ? digits.charAt(0) + \".\" + digits.substring(1) : digits;\n"
    "        String power = String.valueOf(Math.abs(exponent));\n"
    "        return text + marker + (exponent < 0 ? \"-\" : \"+\") + (power.length() < 2 ? \"0\" : \"\") + power;\n"
    "    }\n";

const char* const kCSharpFormat =
    "    // C# prints a double or a float with the fewest digits that identify it, without \".0\",\n"
    "    // plain for exponents -4 to 16 (-4 to 8 for a float), otherwise like \"1E+17\".\n"
    "    private static String formatShortest(double value, boolean isFloat) {\n"
    "        if (Double.isNaN(value)) {\n"
    "            return \"NaN\";\n"
    "        }\n"
    "        if (Double.isInfinite(value)) {\n"
    "            return value > 0 ? \"Infinity\" : \"-Infinity\";\n"
    "        }\n"
    "        if (value == 0) {\n"
    "            return 1 / value < 0 ? \"-0\" : \"0\";\n"
    "        }\n"
    "        String[] found = shortestDigits(Math.abs(value), isFloat);\n"
    "        int exponent = Integer.parseInt(found[1]);\n"
    "        String sign = value < 0 ? \"-\" : \"\";\n"
    "        if (exponent >= -4 && exponent < (isFloat ? 9 : 17)) {\n"
    "            return sign + placeDecimalPoint(found[0], exponent, false);\n"
    "        }\n"
    "        return sign + scientific(found[0], exponent, \"E\");\n"
    "    }\n\n"
    "    private static String formatNumber(double value) {\n"
    "        return formatShortest(value, false);\n"
    "    }\n\n"
    "    private static String formatFloat(float value) {\n"
    "        return formatShortest(value, true);\n"
    "    }\n";

const char* const kPythonFormat =
    "    // Python prints a float with the fewest digits that identify it, plain for exponents\n"
    "    // -4 to 15 (\"10.0\", \"0.0001\"), otherwise like \"1e+16\".\n"
    "    private static String formatNumber(double value) {\n"
    "        if (Double.isNaN(value)) {\n"
    "            return \"nan\";\n"
    "        }\n"
    "        if (Double.isInfinite(value)) {\n"
    "            return value > 0 ? \"inf\" : \"-inf\";\n"
    "        }\n"
    "        if (value == 0) {\n"
    "            return 1 / value < 0 ? \"-0.0\" : \"0.0\";\n"
    "        }\n"
    "        String[] found = shortestDigits(Math.abs(value), false);\n"
    "        int exponent = Integer.parseInt(found[1]);\n"
    "        String sign = value < 0 ? \"-\" : \"\";\n"
    "        if (exponent >= -4 && exponent < 16) {\n"
    "            return sign + placeDecimalPoint(found[0], exponent, true);\n"
    "        }\n"
    "        return sign + scientific(found[0], exponent, \"e\");\n"
    "    }\n";

const char* const kReadLineHelper =
    "    // Python's input(prompt) and C#'s Console.ReadLine(): print the prompt, read one line.\n"
    "    private static String readLine(Scanner input, String prompt) {\n"
    "        System.out.print(prompt);\n"
    "        System.out.flush();\n"
    "        return input.hasNextLine() ? input.nextLine() : \"\";\n"
    "    }\n";

std::string unicodeEscape(unsigned char byte)
{
    const char* digits = "0123456789abcdef";
    return std::string("\\u00") + digits[byte >> 4] + digits[byte & 15];
}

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
    value = std::stoll(codegen::literalValue(node));
    return true;
}

bool isNumeric(const std::string& type)
{
    return type == "int" || type == "float" || type == "double" || type == "char";
}

bool isFloating(const std::string& type)
{
    return type == "float" || type == "double";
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

int binaryPrecedence(const std::string& op)
{
    if (op == "||") return kOr;
    if (op == "&&") return kAnd;
    if (op == "==" || op == "!=") return kEquality;
    if (op == "<" || op == ">" || op == "<=" || op == ">=") return kRelational;
    if (op == "+" || op == "-") return kAdditive;
    return kMultiplicative;
}

std::string javaType(const std::string& type)
{
    if (type == "bool")
        return "boolean";
    if (type == "string")
        return "String";
    return type;
}

// Java refuses to read a local variable that might not have been assigned. C++ allows it
// (an int holds garbage, a string is empty), so every declaration gets a starting value.
std::string defaultValue(const std::string& type)
{
    if (type == "bool")
        return "false";
    if (type == "string")
        return "\"\"";
    if (type == "char")
        return "'\\0'";
    return "0";
}

// Names that are fine in C++ but are Java keywords, or are already used by the generated
// class itself (args, input, formatNumber, the classes we refer to).
bool isJavaReserved(const std::string& name)
{
    static const std::set<std::string> reserved = {
        "abstract", "assert", "boolean", "break", "byte", "case", "catch", "class", "const",
        "continue", "default", "do", "enum", "extends", "final", "finally", "goto", "implements",
        "import", "instanceof", "interface", "long", "native", "new", "null", "package",
        "private", "protected", "public", "record", "short", "static", "strictfp", "super",
        "switch", "synchronized", "this", "throw", "throws", "transient", "try", "var", "void",
        "volatile", "yield", "_",
        "args", "input", "formatNumber", "Main", "String", "System", "Scanner", "Double", "Boolean",
        "BigDecimal", "MathContext", "RoundingMode", "Locale", "Math", "Integer", "Float",
        "formatFloat", "formatShortest", "shortestDigits", "placeDecimalPoint", "scientific",
        "readLine"};
    return reserved.count(name) > 0;
}

std::string wrap(const std::string& text, int precedence, int minimumPrecedence)
{
    return precedence < minimumPrecedence ? "(" + text + ")" : text;
}

bool isDoubleLiteral(const AstNode* node)
{
    return node != nullptr && node->kind == AstKind::Literal && node->type == "double";
}

// A double literal, or one negated literal, can simply be written as a float literal: 2.5 as
// 2.5f and -2.5 as -2.5f. Returns "" for every other expression (those get a (float) cast).
std::string asFloatLiteral(const AstNode& node)
{
    if (isDoubleLiteral(&node))
        return node.value + "f";
    if (node.kind == AstKind::Unary && node.op == "-" && isDoubleLiteral(node.child(0)))
        return "-" + node.child(0)->value + "f";
    return "";
}

// Java needs an explicit cast for every conversion that may lose information.
bool needsCast(const std::string& targetType, const std::string& valueType)
{
    if (targetType == "int")
        return isFloating(valueType);
    if (targetType == "char")
        return valueType == "int" || isFloating(valueType);
    if (targetType == "float")
        return valueType == "double";
    return false;
}

// In a cout chain, does this item already produce a Java String?
bool printsAsText(const AstNode& item)
{
    return item.kind == AstKind::Endl || item.type == "string" || isFloating(item.type);
}

std::string scannerCall(const std::string& type)
{
    if (type == "int")    return "input.nextInt()";
    if (type == "float")  return "input.nextFloat()";
    if (type == "double") return "input.nextDouble()";
    // cin >> c takes one character, not a whole word: find the next non-blank character and
    // leave the rest of the word for the following read.
    if (type == "char")   return "input.findWithinHorizon(\"\\\\S\", 0).charAt(0)";
    if (type == "bool")   return "input.nextInt() != 0";   // C++ reads a bool as 0 or 1
    return "input.next()";                                  // a string: one word, like cin
}

bool isReturnZero(const AstNode& node)
{
    const AstNode* value = node.child(0);
    return node.kind == AstKind::Return && value != nullptr &&
           value->kind == AstKind::Literal && value->value == "0";
}

const AstNode& mainBody(const AstNode& program)
{
    if (program.children.size() == 1 && program.children[0]->kind == AstKind::Block)
        return *program.children[0];
    return program;
}

} // namespace

std::string JavaGenerator::generate(const AstNode& program)
{
    std::vector<Diagnostic> ignored;
    return generate(program, GenerationContext{}, ignored);
}

std::string JavaGenerator::generate(const AstNode& program, const GenerationContext& generationContext,
                                    std::vector<Diagnostic>& diagnosticsOut)
{
    context = generationContext;
    diagnostics = &diagnosticsOut;
    scopes.clear();
    body.clear();
    usesScanner = false;
    usesFormatNumber = false;
    usesFormatFloat = false;
    usesReadLine = false;

    // The body is generated first because only then do we know which imports are needed.
    indentLevel = 2;
    enterScope();
    emitStatements(mainBody(program), true);
    exitScope();
    return assembleClass();
}

std::string JavaGenerator::assembleClass() const
{
    std::string java;
    if (usesScanner)
        java += "import java.util.Locale;\nimport java.util.Scanner;\n";
    if (usesFormatNumber && context.source == Language::Cpp)
        java += "import java.math.BigDecimal;\nimport java.math.MathContext;\n"
                "import java.math.RoundingMode;\n";
    if (usesFormatNumber && context.source != Language::Cpp && !usesScanner)
        java += "import java.util.Locale;\n";
    if (!java.empty())
        java += "\n";

    java += "public class Main {\n";
    java += "    public static void main(String[] args) {\n";
    // A Scanner reads numbers in the computer's language settings (3,5 in French), but cin
    // always expects 3.5: fixing the locale to US keeps the C++ behaviour everywhere.
    if (usesScanner)
        java += "        Scanner input = new Scanner(System.in).useLocale(Locale.US);\n";
    java += body;
    java += "    }\n";
    if (usesFormatNumber && context.source == Language::Cpp)
        java += std::string("\n") + kFormatNumberHelper;
    if (usesFormatNumber && context.source != Language::Cpp) {
        java += std::string("\n") + kDigitHelpers;
        java += std::string("\n") + (context.source == Language::Python ? kPythonFormat : kCSharpFormat);
    }
    if (usesReadLine)
        java += std::string("\n") + kReadLineHelper;
    java += "}\n";
    return java;
}

void JavaGenerator::emitStatements(const AstNode& block, bool dropFinalReturnZero)
{
    const size_t count = block.children.size();
    for (size_t i = 0; i < count; ++i) {
        const AstNode& statement = *block.children[i];
        // Java's main is void and ending it normally already exits with code 0.
        if (dropFinalReturnZero && i + 1 == count && isReturnZero(statement))
            continue;
        emitStatement(statement);
    }
}

void JavaGenerator::emitStatement(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Block:   emitBlock(node); break;
    case AstKind::VarDecl:
    case AstKind::Assign:  line(simpleStatementText(node) + ";"); break;
    case AstKind::If:      emitIf(node, "if"); break;
    case AstKind::While:   emitWhile(node); break;
    case AstKind::For:     emitFor(node); break;
    case AstKind::ForRange: emitForRange(node); break;
    case AstKind::Print:   emitPrint(node); break;
    case AstKind::Read:    emitRead(node); break;
    case AstKind::Return:  emitReturn(node); break;
    default:
        break;   // expressions and Program never appear as statements
    }
}

void JavaGenerator::emitBlock(const AstNode& block)
{
    line("{");
    emitBody(&block);
    line("}");
}

// The body of if / while / for always gets braces in Java: it is clearer, and Java (unlike
// C++) does not accept a lone declaration such as `if (c) int x = 1;` without them.
void JavaGenerator::emitBody(const AstNode* bodyNode)
{
    if (bodyNode == nullptr)
        return;
    ++indentLevel;
    enterScope();
    if (bodyNode->kind == AstKind::Block)
        emitStatements(*bodyNode, false);
    else
        emitStatement(*bodyNode);
    exitScope();
    --indentLevel;
}

void JavaGenerator::emitIf(const AstNode& node, const std::string& prefix)
{
    line(prefix + " (" + condition(*node.child(0)) + ") {");
    emitBody(node.child(1));

    const AstNode* elseStatement = node.child(2);
    if (elseStatement == nullptr) {
        line("}");
    } else if (elseStatement->kind == AstKind::If) {
        emitIf(*elseStatement, "} else if");   // keep "else if" chains flat
    } else {
        line("} else {");
        emitBody(elseStatement);
        line("}");
    }
}

void JavaGenerator::emitWhile(const AstNode& node)
{
    line("while (" + loopCondition(*node.child(0)) + ") {");
    emitBody(node.child(1));
    line("}");
}

void JavaGenerator::emitFor(const AstNode& node)
{
    // Same scope rule as the semantic analyser: the loop variable exists only inside the loop.
    enterScope();
    const std::string init = node.child(0) ? simpleStatementText(*node.child(0)) : "";
    const std::string test = loopCondition(*node.child(1));
    const std::string update = node.child(2) ? simpleStatementText(*node.child(2)) : "";
    line("for (" + init + "; " + test + "; " + update + ") {");
    emitBody(node.child(3));
    line("}");
    exitScope();
}

// Python's "for i in range(a, b, s)" computes the range once and gives i each value in turn,
// whatever the body does: a hidden counter does exactly that, and i keeps the last value.
void JavaGenerator::emitForRange(const AstNode& node)
{
    const std::string variable = javaName(node.name);
    long long step = 1;
    constantInt(*node.child(2), step);

    std::string stop = expression(*node.child(1)).text;
    if (node.child(1)->kind != AstKind::Literal) {
        const std::string stopName = declareLocal(node.name + "Stop", "int");
        line("int " + stopName + " = " + stop + ";");
        stop = stopName;
    }
    const std::string start = expression(*node.child(0)).text;
    enterScope();
    const std::string counter = declareLocal(node.name + "Next", "int");
    line("for (int " + counter + " = " + start + "; " + counter + (step > 0 ? " < " : " > ") +
         stop + "; " + counter + " += " + std::to_string(step) + ") {");
    ++indentLevel;
    line(variable + " = " + counter + ";");
    --indentLevel;
    emitBody(node.child(3));
    line("}");
    exitScope();
}

void JavaGenerator::emitPrint(const AstNode& node)
{
    // A final endl becomes println; an endl anywhere else becomes "\n" inside the text.
    const bool endsWithEndl = !node.children.empty() && node.children.back()->kind == AstKind::Endl;
    const size_t itemCount = endsWithEndl ? node.children.size() - 1 : node.children.size();
    const std::string method = endsWithEndl ? "System.out.println" : "System.out.print";
    const std::string argument = itemCount > 0 ? printArgument(node, itemCount) : "";
    line(method + "(" + argument + ");");
}

void JavaGenerator::emitRead(const AstNode& node)
{
    usesScanner = true;
    for (const auto& target : node.children)
        line(javaName(target->name) + " = " + scannerCall(typeOfVariable(target->name)) + ";");
}

void JavaGenerator::emitReturn(const AstNode& node)
{
    // Leaving main early: System.exit gives the operating system the same exit code.
    const AstNode* value = node.child(0);
    std::string code = value != nullptr ? expression(*value).text : "0";
    if (value != nullptr && isFloating(value->type))
        code = "(int) (" + code + ")";
    line("System.exit(" + code + ");");
}

std::string JavaGenerator::simpleStatementText(const AstNode& node)
{
    return node.kind == AstKind::VarDecl ? declarationText(node) : assignmentText(node);
}

std::string JavaGenerator::declarationText(const AstNode& node)
{
    // The initializer is translated before the name is declared, so in `int x = x + 1;`
    // inside a block the x on the right still means the outer x (as in the analyser).
    const AstNode* initializer = node.child(0);
    const std::string value = initializer != nullptr ? convertedTo(*initializer, node.dataType).text
                                                     : defaultValue(node.dataType);
    const std::string name = declareLocal(node.name, node.dataType);
    return javaType(node.dataType) + " " + name + " = " + value;
}

std::string JavaGenerator::assignmentText(const AstNode& node)
{
    const std::string name = javaName(node.name);
    if (node.op == "++" || node.op == "--")
        return name + node.op;

    const AstNode* value = node.child(0);
    if (value == nullptr)
        return name;
    if (node.op == "=" && !codegen::compoundFromSource(node, typeOfVariable(node.name)).empty())
        return name + " " + codegen::compoundFromSource(node, typeOfVariable(node.name)) + " " +
               expression(*value->child(1)).text;
    if (node.op == "=")
        return name + " = " + convertedTo(*value, typeOfVariable(node.name)).text;
    if (typeOfVariable(node.name) == "string" && value->type != "string")
        return name + " += " + textOf(*value).text;
    // Java's compound operators convert the result back to the variable's type, as C++ does,
    // so `count += 1.5` needs no cast here.
    return name + " " + node.op + " " + expression(*value).text;
}

std::string JavaGenerator::printArgument(const AstNode& print, size_t itemCount)
{
    // Java's + joins text only once one side is a String: 1 + 2 + "" is "3", "" + 1 + 2 is "12".
    // cout prints each item separately, so start with "" unless the chain is already text.
    const AstNode& first = *print.children[0];
    const bool secondIsText = itemCount > 1 && printsAsText(*print.children[1]);
    std::string argument = printsAsText(first) || secondIsText ? "" : "\"\" + ";

    for (size_t i = 0; i < itemCount; ++i) {
        if (i > 0)
            argument += " + ";
        const AstNode& item = *print.children[i];
        argument += item.kind == AstKind::Endl ? "\"\\n\"" : printPart(item);
    }
    return argument;
}

std::string JavaGenerator::printPart(const AstNode& node)
{
    if (context.source == Language::Java) {
        const JavaExpr value = expression(node);   // a Java program prints as it always did
        return wrap(value.text, value.precedence, kPrimary);
    }
    if (context.source != Language::Cpp && (node.type == "bool" || isFloating(node.type))) {
        const JavaExpr text = textOf(node);
        return wrap(text.text, text.precedence, kPrimary);
    }
    if (node.type == "bool") {
        const JavaExpr number = asNumber(node);       // C++ prints true as 1
        return wrap(number.text, number.precedence, kPrimary);
    }
    if (isFloating(node.type)) {
        usesFormatNumber = true;
        return "formatNumber(" + expression(node).text + ")";
    }
    const JavaExpr value = expression(node);
    return wrap(value.text, value.precedence, kPrimary);
}

JavaGenerator::JavaExpr JavaGenerator::expression(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Literal:  return literal(node);
    case AstKind::Variable: return {javaName(node.name), kPrimary};
    case AstKind::Binary:   return binary(node);
    case AstKind::Unary:    return unary(node);
    case AstKind::Cast:     return cast(node);
    case AstKind::InputToken:
        usesScanner = true;
        return {scannerCall(node.dataType), kPrimary};
    case AstKind::InputLine: return inputLine(node);
    default:                return {"", kPrimary};
    }
}

// The text the SOURCE language would produce for this value: when it is printed, joined to a
// string (C# "a" + x), or converted with str(x) (Python) / ToString() (C#).
JavaGenerator::JavaExpr JavaGenerator::textOf(const AstNode& node)
{
    const std::string& type = node.type;
    const JavaExpr value = expression(node);
    if (type == "string")
        return value;
    if (type == "char" || type == "int" || context.source == Language::Java)
        return {"String.valueOf(" + value.text + ")", kPrimary};
    if (type == "bool") {
        if (context.source == Language::Cpp)
            return {"String.valueOf(" + asNumber(node).text + ")", kPrimary};
        return {wrap(value.text, value.precedence, kUnary) + " ? \"" +
                    codegen::printedTrue(context.source) + "\" : \"" +
                    codegen::printedFalse(context.source) + "\"",
                kTernary};
    }
    usesFormatNumber = true;
    if (type == "float" && context.source == Language::CSharp)
        return {"formatFloat(" + value.text + ")", kPrimary};
    return {"formatNumber(" + value.text + ")", kPrimary};
}

JavaGenerator::JavaExpr JavaGenerator::cast(const AstNode& node)
{
    const AstNode& value = *node.child(0);
    const std::string& to = node.dataType;
    if (to == "string")
        return textOf(value);
    if (value.type == "string") {
        const JavaExpr text = expression(value);
        const std::string trimmed = wrap(text.text, text.precedence, kPrimary) + ".trim()";
        if (to == "int")
            return {"Integer.parseInt(" + trimmed + ")", kPrimary};
        if (to == "float")
            return {"Float.parseFloat(" + trimmed + ")", kPrimary};
        return {"Double.parseDouble(" + trimmed + ")", kPrimary};
    }
    if (value.type == "bool")
        return asNumber(value);
    if (to == value.type)
        return expression(value);
    const JavaExpr inner = expression(value);
    return {"(" + javaType(to) + ") " + wrap(inner.text, inner.precedence, kUnary), kUnary};
}

JavaGenerator::JavaExpr JavaGenerator::inputLine(const AstNode& node)
{
    usesScanner = true;
    const AstNode* prompt = node.child(0);
    if (prompt == nullptr)
        return {"input.nextLine()", kPrimary};
    usesReadLine = true;
    return {"readLine(input, " + expression(*prompt).text + ")", kPrimary};
}

JavaGenerator::JavaExpr JavaGenerator::literal(const AstNode& node)
{
    if (context.source != Language::Cpp) {
        const std::string value = codegen::literalValue(node);
        if (node.type == "string")
            return {"\"" + codegen::escapeText(value, '"', unicodeEscape) + "\"", kPrimary};
        if (node.type == "char") {
            if (value == "'")
                return {"'\\''", kPrimary};
            if (value == "\"")
                return {"'\"'", kPrimary};
            return {"'" + codegen::escapeText(value.empty() ? std::string(1, '\0') : value, '\'',
                                              unicodeEscape) + "'",
                    kPrimary};
        }
        if (node.type == "bool")
            return {value == "true" ? "true" : "false", kPrimary};
        if (node.type == "float")
            return {value + "f", kPrimary};
        return {value, kPrimary};
    }
    // int, double, char and string literals are written the same way in both languages,
    // except some escape sequences (\a, \v, \?, \x41) that Java does not have.
    if (node.type == "string" || node.type == "char")
        return {toJavaEscapes(node.value), kPrimary};
    return {node.value, kPrimary};
}

JavaGenerator::JavaExpr JavaGenerator::binary(const AstNode& node)
{
    const AstNode& left = *node.child(0);
    const AstNode& right = *node.child(1);
    const std::string& op = node.op;

    // C# and Python sources: text joined with a number or a bool is written their way.
    if (op == "+" && node.type == "string" && context.source != Language::Cpp) {
        // Java turns an int or a char into text by itself; booleans and real numbers are
        // written the source language's way.
        auto operand = [this](const AstNode& side) {
            return side.type == "bool" || isFloating(side.type) ? textOf(side) : expression(side);
        };
        const JavaExpr leftText = operand(left);
        const JavaExpr rightText = operand(right);
        return {wrap(leftText.text, leftText.precedence, kAdditive) + " + " +
                    wrap(rightText.text, rightText.precedence, kAdditive + 1),
                kAdditive};
    }
    const bool integers = (codegen::isIntegral(left.type) || left.type == "bool") &&
                          (codegen::isIntegral(right.type) || right.type == "bool");
    if (op == "real/") {
        const JavaExpr leftValue = asNumber(left);
        const JavaExpr rightValue = asNumber(right);
        const std::string leftText = integers ? "(double) " + wrap(leftValue.text, leftValue.precedence, kUnary)
                                              : wrap(leftValue.text, leftValue.precedence, kMultiplicative);
        return {leftText + " / " + wrap(rightValue.text, rightValue.precedence, kMultiplicative + 1),
                kMultiplicative};
    }
    if (op == "floor/" || op == "floor%") {
        const JavaExpr leftValue = asNumber(left);
        const JavaExpr rightValue = asNumber(right);
        if (op == "floor/" && !integers)
            return {"Math.floor(" + wrap(leftValue.text, leftValue.precedence, kMultiplicative) +
                        " / " + wrap(rightValue.text, rightValue.precedence, kMultiplicative + 1) + ")",
                    kPrimary};
        return {std::string(op == "floor/" ? "Math.floorDiv(" : "Math.floorMod(") + leftValue.text +
                    ", " + rightValue.text + ")",
                kPrimary};
    }
    // Java has no < on strings: compareTo compares them character by character.
    const bool isOrdering = op == "<" || op == ">" || op == "<=" || op == ">=";
    if (isOrdering && left.type == "string") {
        const JavaExpr receiver = expression(left);
        return {wrap(receiver.text, receiver.precedence, kPrimary) + ".compareTo(" +
                    expression(right).text + ") " + op + " 0",
                kRelational};
    }

    // Java's == on strings compares object identity; equals() compares the text, like C++.
    if ((op == "==" || op == "!=") && left.type == "string") {
        const JavaExpr receiver = expression(left);
        const std::string call = wrap(receiver.text, receiver.precedence, kPrimary) +
                                 ".equals(" + expression(right).text + ")";
        return op == "==" ? JavaExpr{call, kPrimary} : JavaExpr{"!" + call, kUnary};
    }

    // Java compares two booleans with == and != only; for < > <= >= C++ turns them into 1 and 0.
    const bool comparesBooleans = (op == "==" || op == "!=") && left.type == "bool" &&
                                  right.type == "bool";
    const JavaExpr leftText = operand(left, op, comparesBooleans);
    const JavaExpr rightText = operand(right, op, comparesBooleans);

    // Operators are left-associative, so an equal-precedence operator on the right needs
    // parentheses: a - (b - c) is not a - b - c.
    const int precedence = binaryPrecedence(op);
    return {wrap(leftText.text, leftText.precedence, precedence) + " " + op + " " +
                wrap(rightText.text, rightText.precedence, precedence + 1),
            precedence};
}

JavaGenerator::JavaExpr JavaGenerator::operand(const AstNode& node, const std::string& op,
                                               bool comparesBooleans)
{
    if (op == "&&" || op == "||")
        return asBoolean(node);
    if (comparesBooleans)
        return expression(node);   // true == false is valid Java as it is
    // Java has no arithmetic or ordering on boolean, so use 1 and 0 as C++ does.
    return asNumber(node);
}

JavaGenerator::JavaExpr JavaGenerator::unary(const AstNode& node)
{
    const AstNode& operandNode = *node.child(0);
    const JavaExpr value = expression(operandNode);
    const std::string operandText = wrap(value.text, value.precedence, kUnary);

    if (node.op == "!") {
        if (operandNode.type == "bool")
            return {"!" + operandText, kUnary};
        if (operandNode.type == "string")
            return {wrap(value.text, value.precedence, kPrimary) + ".isEmpty()", kPrimary};
        return {operandText + " == 0", kEquality};   // !n on a number means "n is zero"
    }
    // "- -x" must not become "--x", which Java reads as the decrement operator.
    if (!operandText.empty() && operandText.front() == '-')
        return {"-(" + operandText + ")", kUnary};
    return {"-" + operandText, kUnary};
}

JavaGenerator::JavaExpr JavaGenerator::asNumber(const AstNode& node)
{
    const JavaExpr value = expression(node);
    if (node.type != "bool")
        return value;
    return {wrap(value.text, value.precedence, kUnary) + " ? 1 : 0", kTernary};
}

JavaGenerator::JavaExpr JavaGenerator::asBoolean(const AstNode& node)
{
    const JavaExpr value = expression(node);
    if (node.type == "string")
        return {"!" + wrap(value.text, value.precedence, kPrimary) + ".isEmpty()", kUnary};
    if (!isNumeric(node.type))
        return value;
    return {wrap(value.text, value.precedence, kUnary) + " != 0", kEquality};
}

// The value as it must be written to be stored in a variable of `targetType`.
JavaGenerator::JavaExpr JavaGenerator::convertedTo(const AstNode& node, const std::string& targetType)
{
    const std::string& valueType = node.type;
    if (targetType == "bool")
        return asBoolean(node);
    if (valueType == "bool") {
        const JavaExpr number = asNumber(node);
        if (targetType != "char")
            return number;
        return {"(char) (" + number.text + ")", kUnary};
    }
    const std::string floatLiteral = asFloatLiteral(node);
    if (targetType == "float" && valueType == "double" && !floatLiteral.empty())
        return {floatLiteral, kUnary};
    if (needsCast(targetType, valueType))
        return {"(" + targetType + ") (" + expression(node).text + ")", kUnary};
    return expression(node);
}

std::string JavaGenerator::condition(const AstNode& node)
{
    return asBoolean(node).text;   // Java conditions must be boolean: n becomes n != 0
}

// javac checks reachability: after a loop whose condition is the constant true (no variable
// in it, e.g. while (1)) it rejects every following statement, and it rejects the body of a
// loop whose condition is the constant false. C++ accepts both. Wrapping such a condition in
// Boolean.valueOf keeps its value but stops javac from treating it as a constant.
std::string JavaGenerator::loopCondition(const AstNode& node)
{
    if (mentionsVariable(node))
        return condition(node);
    return "Boolean.valueOf(" + condition(node) + ")";
}

void JavaGenerator::enterScope()
{
    scopes.emplace_back();
}

void JavaGenerator::exitScope()
{
    if (!scopes.empty())
        scopes.pop_back();
}

// C++ lets an inner block reuse the name of an outer variable; Java does not allow a local
// variable to hide another local. So the inner one gets a fresh name (x_2, x_3, ...).
std::string JavaGenerator::declareLocal(const std::string& name, const std::string& type)
{
    const std::string base = isJavaReserved(name) ? name + "_" : name;
    std::string candidate = base;
    for (int suffix = 2; javaNameVisible(candidate); ++suffix)
        candidate = base + "_" + std::to_string(suffix);

    if (scopes.empty())
        enterScope();
    scopes.back()[name] = JavaLocal{candidate, type};
    return candidate;
}

const JavaGenerator::JavaLocal* JavaGenerator::findLocal(const std::string& name) const
{
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
        const auto found = scope->find(name);
        if (found != scope->end())
            return &found->second;
    }
    return nullptr;
}

bool JavaGenerator::javaNameVisible(const std::string& candidate) const
{
    for (const auto& scope : scopes) {
        for (const auto& entry : scope) {
            if (entry.second.javaName == candidate)
                return true;
        }
    }
    return false;
}

std::string JavaGenerator::javaName(const std::string& name) const
{
    const JavaLocal* local = findLocal(name);
    return local != nullptr ? local->javaName : name;
}

std::string JavaGenerator::typeOfVariable(const std::string& name) const
{
    const JavaLocal* local = findLocal(name);
    return local != nullptr ? local->type : "";
}

void JavaGenerator::line(const std::string& text)
{
    body += std::string(static_cast<size_t>(indentLevel) * 4, ' ') + text + "\n";
}
