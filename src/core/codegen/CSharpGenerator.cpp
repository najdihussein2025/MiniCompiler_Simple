// CSharpGenerator.cpp
// Syntax-directed translation to C#, one rule per AST node kind (see CSharpGenerator.h).

#include "CSharpGenerator.h"

#include <cstdlib>

using namespace codegen;

namespace {

// C# operator precedence, lowest first.
const int kConditional = 1;
const int kOr = 2;
const int kAnd = 3;
const int kEquality = 4;
const int kRelational = 5;
const int kAdditive = 6;
const int kMultiplicative = 7;
const int kUnary = 8;
const int kPrimary = 9;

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

std::string defaultValue(const std::string& type)
{
    if (type == "bool")   return "false";
    if (type == "string") return "\"\"";
    if (type == "char")   return "'\\0'";
    if (type == "double") return "0.0";
    if (type == "float")  return "0.0f";
    return "0";
}

const std::set<std::string>& reservedNames()
{
    static const std::set<std::string> names = {
        "abstract", "as", "base", "bool", "break", "byte", "case", "catch", "char", "checked",
        "class", "const", "continue", "decimal", "default", "delegate", "do", "double", "else",
        "enum", "event", "explicit", "extern", "false", "finally", "fixed", "float", "for",
        "foreach", "goto", "if", "implicit", "in", "int", "interface", "internal", "is", "lock",
        "long", "namespace", "new", "null", "object", "operator", "out", "override", "params",
        "private", "protected", "public", "readonly", "ref", "return", "sbyte", "sealed",
        "short", "sizeof", "stackalloc", "static", "string", "struct", "switch", "this", "throw",
        "true", "try", "typeof", "uint", "ulong", "unchecked", "unsafe", "ushort", "using",
        "virtual", "void", "volatile", "while", "var", "dynamic", "value", "args",
        "Program", "Main", "Console", "Math", "Environment", "CultureInfo", "NumberStyles",
        "System", "FloorDiv", "FloorMod", "FormatNumber", "FormatFloat", "FormatShortest",
        "ShortestDigits", "PlaceDecimalPoint", "Scientific", "ReadWord", "ReadInt",
        "ReadDouble", "ReadFloat", "ReadChar", "ReadBool", "ReadLine", "NextChar", "pending"};
    return names;
}

std::string unicodeEscape(unsigned char byte)
{
    const char* digits = "0123456789abcdef";
    return std::string("\\u00") + digits[byte >> 4] + digits[byte & 15];
}

std::string charLiteral(const std::string& value)
{
    const unsigned char byte = value.empty() ? 0 : static_cast<unsigned char>(value[0]);
    if (byte == '\'')
        return "'\\''";
    if (byte == '"')
        return "'\"'";
    return "'" + escapeText(std::string(1, static_cast<char>(byte)), '\'', unicodeEscape) + "'";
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
    value = std::stoll(literalValue(node));
    return true;
}

bool usesWordInput(const AstNode& node)
{
    if (node.kind == AstKind::InputToken || node.kind == AstKind::Read)
        return true;
    for (const auto& child : node.children) {
        if (child && usesWordInput(*child))
            return true;
    }
    return false;
}

const char* const kFloorHelpers =
    "    // Python's // and % round toward minus infinity; C#'s / and % round toward zero.\n"
    "    static int FloorDiv(int a, int b)\n"
    "    {\n"
    "        int quotient = a / b;\n"
    "        if (a % b != 0 && (a < 0) != (b < 0))\n"
    "        {\n"
    "            quotient = quotient - 1;\n"
    "        }\n"
    "        return quotient;\n"
    "    }\n\n"
    "    static int FloorMod(int a, int b)\n"
    "    {\n"
    "        int remainder = a % b;\n"
    "        if (remainder != 0 && (remainder < 0) != (b < 0))\n"
    "        {\n"
    "            remainder = remainder + b;\n"
    "        }\n"
    "        return remainder;\n"
    "    }\n";

const char* const kWordHelpers =
    "    // C# reads whole lines; cin and Scanner read one word at a time. This small reader\n"
    "    // does the latter, and ReadLine shares it so that both can be mixed.\n"
    "    static int pending = -1;\n\n"
    "    static int NextChar()\n"
    "    {\n"
    "        if (pending != -1)\n"
    "        {\n"
    "            int c = pending;\n"
    "            pending = -1;\n"
    "            return c;\n"
    "        }\n"
    "        return Console.In.Read();\n"
    "    }\n\n"
    "    static string ReadWord()\n"
    "    {\n"
    "        int c = NextChar();\n"
    "        while (c != -1 && char.IsWhiteSpace((char) c))\n"
    "        {\n"
    "            c = NextChar();\n"
    "        }\n"
    "        string word = \"\";\n"
    "        while (c != -1 && !char.IsWhiteSpace((char) c))\n"
    "        {\n"
    "            word += (char) c;\n"
    "            c = NextChar();\n"
    "        }\n"
    "        pending = c;\n"
    "        return word;\n"
    "    }\n\n"
    "    static int ReadInt()\n"
    "    {\n"
    "        return int.Parse(ReadWord(), CultureInfo.InvariantCulture);\n"
    "    }\n\n"
    "    static double ReadDouble()\n"
    "    {\n"
    "        return double.Parse(ReadWord(), NumberStyles.Float, CultureInfo.InvariantCulture);\n"
    "    }\n\n"
    "    static float ReadFloat()\n"
    "    {\n"
    "        return float.Parse(ReadWord(), NumberStyles.Float, CultureInfo.InvariantCulture);\n"
    "    }\n\n"
    "    static bool ReadBool()\n"
    "    {\n"
    "        return ReadInt() != 0;\n"
    "    }\n\n"
    "    static char ReadChar()\n"
    "    {\n"
    "        int c = NextChar();\n"
    "        while (c != -1 && char.IsWhiteSpace((char) c))\n"
    "        {\n"
    "            c = NextChar();\n"
    "        }\n"
    "        return c == -1 ? '\\0' : (char) c;\n"
    "    }\n\n"
    "    static string ReadLine(string prompt = \"\")\n"
    "    {\n"
    "        Console.Write(prompt);\n"
    "        string text = \"\";\n"
    "        int c = NextChar();\n"
    "        while (c != -1 && c != '\\n')\n"
    "        {\n"
    "            text += (char) c;\n"
    "            c = NextChar();\n"
    "        }\n"
    "        return text.EndsWith(\"\\r\") ? text.Substring(0, text.Length - 1) : text;\n"
    "    }\n";

const char* const kLineHelper =
    "    // Python's input(prompt): prints the prompt, reads one line (\"\" at the end of input).\n"
    "    static string ReadLine(string prompt = \"\")\n"
    "    {\n"
    "        Console.Write(prompt);\n"
    "        return Console.ReadLine() ?? \"\";\n"
    "    }\n";

const char* const kDigitHelpers =
    "    // The digits of a number placed around the decimal point: \"1234\" with exponent 1 is\n"
    "    // \"12.34\"; pointZero writes \"12.0\" rather than \"12\".\n"
    "    static string PlaceDecimalPoint(string digits, int exponent, bool pointZero)\n"
    "    {\n"
    "        string whole;\n"
    "        string fraction;\n"
    "        if (exponent >= 0)\n"
    "        {\n"
    "            whole = digits.Length > exponent + 1 ? digits.Substring(0, exponent + 1) : digits.PadRight(exponent + 1, '0');\n"
    "            fraction = digits.Length > exponent + 1 ? digits.Substring(exponent + 1) : \"\";\n"
    "        }\n"
    "        else\n"
    "        {\n"
    "            whole = \"0\";\n"
    "            fraction = new string('0', -exponent - 1) + digits;\n"
    "        }\n"
    "        if (fraction.Length == 0)\n"
    "        {\n"
    "            return pointZero ? whole + \".0\" : whole;\n"
    "        }\n"
    "        return whole + \".\" + fraction;\n"
    "    }\n\n"
    "    // \"1234\" with exponent 7 is \"1.234\" + marker + 7 (\"1.234E7\", \"1.234e+07\", ...).\n"
    "    static string Scientific(string digits, int exponent, bool pointZero, string marker,\n"
    "                             bool plusSign, int exponentDigits)\n"
    "    {\n"
    "        string text = digits.Substring(0, 1);\n"
    "        if (digits.Length > 1)\n"
    "        {\n"
    "            text += \".\" + digits.Substring(1);\n"
    "        }\n"
    "        else if (pointZero)\n"
    "        {\n"
    "            text += \".0\";\n"
    "        }\n"
    "        string sign = exponent < 0 ? \"-\" : (plusSign ? \"+\" : \"\");\n"
    "        return text + marker + sign + Math.Abs(exponent).ToString(CultureInfo.InvariantCulture).PadLeft(exponentDigits, '0');\n"
    "    }\n\n"
    "    // The first `significant` digits of value (value > 0) as C#'s \"E\" format writes them,\n"
    "    // or the fewest that read back as the same number when significant is 0.\n"
    "    static void Digits(double value, bool isFloat, int significant, out string digits, out int exponent)\n"
    "    {\n"
    "        string text = \"\";\n"
    "        for (int precision = 0; precision <= 16; precision++)\n"
    "        {\n"
    "            if (significant > 0)\n"
    "            {\n"
    "                precision = significant - 1;\n"
    "            }\n"
    "            text = value.ToString(\"E\" + precision, CultureInfo.InvariantCulture);\n"
    "            double back = double.Parse(text, NumberStyles.Float, CultureInfo.InvariantCulture);\n"
    "            if (significant > 0 || (isFloat ? (float) back == (float) value : back == value))\n"
    "            {\n"
    "                break;\n"
    "            }\n"
    "        }\n"
    "        int e = text.IndexOf('E');\n"
    "        digits = text.Substring(0, e).Replace(\".\", \"\").TrimEnd('0');\n"
    "        if (digits.Length == 0)\n"
    "        {\n"
    "            digits = \"0\";\n"
    "        }\n"
    "        exponent = int.Parse(text.Substring(e + 1), CultureInfo.InvariantCulture);\n"
    "    }\n";

const char* const kCppFormat =
    "    // C++ prints float and double like printf(\"%g\"): 6 significant digits, no trailing\n"
    "    // zeros, and scientific notation when the exponent is below -4 or at least 6.\n"
    "    static string FormatNumber(double value)\n"
    "    {\n"
    "        if (double.IsNaN(value))\n"
    "        {\n"
    "            return \"nan\";\n"
    "        }\n"
    "        if (double.IsInfinity(value))\n"
    "        {\n"
    "            return value > 0 ? \"inf\" : \"-inf\";\n"
    "        }\n"
    "        if (value == 0)\n"
    "        {\n"
    "            return double.IsNegative(value) ? \"-0\" : \"0\";\n"
    "        }\n"
    "        Digits(Math.Abs(value), false, 6, out string digits, out int exponent);\n"
    "        string sign = value < 0 ? \"-\" : \"\";\n"
    "        if (exponent >= -4 && exponent < 6)\n"
    "        {\n"
    "            return sign + PlaceDecimalPoint(digits, exponent, false);\n"
    "        }\n"
    "        return sign + Scientific(digits, exponent, false, \"e\", true, 2);\n"
    "    }\n\n"
    "    static string FormatFloat(float value)\n"
    "    {\n"
    "        return FormatNumber(value);\n"
    "    }\n";

const char* const kJavaFormat =
    "    // Java prints a double or a float with the fewest digits that identify it, plain\n"
    "    // from 0.001 to 10^7 (\"10.0\"), otherwise like \"1.0E7\".\n"
    "    static string FormatShortest(double value, bool isFloat)\n"
    "    {\n"
    "        if (double.IsNaN(value))\n"
    "        {\n"
    "            return \"NaN\";\n"
    "        }\n"
    "        if (double.IsInfinity(value))\n"
    "        {\n"
    "            return value > 0 ? \"Infinity\" : \"-Infinity\";\n"
    "        }\n"
    "        if (value == 0)\n"
    "        {\n"
    "            return double.IsNegative(value) ? \"-0.0\" : \"0.0\";\n"
    "        }\n"
    "        Digits(Math.Abs(value), isFloat, 0, out string digits, out int exponent);\n"
    "        string sign = value < 0 ? \"-\" : \"\";\n"
    "        if (exponent >= -3 && exponent < 7)\n"
    "        {\n"
    "            return sign + PlaceDecimalPoint(digits, exponent, true);\n"
    "        }\n"
    "        return sign + Scientific(digits, exponent, true, \"E\", false, 1);\n"
    "    }\n\n"
    "    static string FormatNumber(double value)\n"
    "    {\n"
    "        return FormatShortest(value, false);\n"
    "    }\n\n"
    "    static string FormatFloat(float value)\n"
    "    {\n"
    "        return FormatShortest(value, true);\n"
    "    }\n";

const char* const kPythonFormat =
    "    // Python prints a float with the fewest digits that identify it, plain for exponents\n"
    "    // -4 to 15 (\"10.0\", \"0.0001\"), otherwise like \"1e+16\".\n"
    "    static string FormatNumber(double value)\n"
    "    {\n"
    "        if (double.IsNaN(value))\n"
    "        {\n"
    "            return \"nan\";\n"
    "        }\n"
    "        if (double.IsInfinity(value))\n"
    "        {\n"
    "            return value > 0 ? \"inf\" : \"-inf\";\n"
    "        }\n"
    "        if (value == 0)\n"
    "        {\n"
    "            return double.IsNegative(value) ? \"-0.0\" : \"0.0\";\n"
    "        }\n"
    "        Digits(Math.Abs(value), false, 0, out string digits, out int exponent);\n"
    "        string sign = value < 0 ? \"-\" : \"\";\n"
    "        if (exponent >= -4 && exponent < 16)\n"
    "        {\n"
    "            return sign + PlaceDecimalPoint(digits, exponent, true);\n"
    "        }\n"
    "        return sign + Scientific(digits, exponent, false, \"e\", true, 2);\n"
    "    }\n";

} // namespace

std::string CSharpGenerator::generate(const AstNode& program, const GenerationContext& generationContext,
                                      std::vector<Diagnostic>& diagnosticsOut)
{
    context = generationContext;
    diagnostics = &diagnosticsOut;
    names = LocalNames(LocalNames::Policy::UniqueInProgram, reservedNames());
    helpers.clear();
    body.clear();
    readsWords = usesWordInput(program);

    indentLevel = 2;
    names.enterScope();
    emitStatements(mainBody(program), true);
    names.exitScope();

    std::string code = "using System;\nusing System.Globalization;\n\nclass Program\n{\n";
    code += "    static void Main()\n    {\n";
    code += "        // Numbers are written and read the same way on every computer (2.5, never 2,5).\n";
    code += "        CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;\n";
    code += body;
    code += "    }\n";
    const std::string helperText = helperCode();
    if (!helperText.empty())
        code += "\n" + helperText;
    code += "}\n";
    return code;
}

std::string CSharpGenerator::helperCode() const
{
    std::string code;
    auto add = [&code](const char* text) {
        if (!code.empty())
            code += "\n";
        code += text;
    };
    if (helpers.count("floor"))
        add(kFloorHelpers);
    if (helpers.count("words"))
        add(kWordHelpers);
    else if (helpers.count("line"))
        add(kLineHelper);
    if (helpers.count("format")) {
        add(kDigitHelpers);
        if (context.source == Language::Cpp)
            add(kCppFormat);
        else if (context.source == Language::Java)
            add(kJavaFormat);
        else
            add(kPythonFormat);
    }
    return code;
}

void CSharpGenerator::emitStatements(const AstNode& block, bool dropFinalReturnZero)
{
    const size_t count = block.children.size();
    for (size_t i = 0; i < count; ++i) {
        const AstNode& statement = *block.children[i];
        if (dropFinalReturnZero && i + 1 == count && isReturnZero(statement))
            continue;
        emitStatement(statement);
    }
}

void CSharpGenerator::emitStatement(const AstNode& node)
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
        openBrace("while (" + condition(*node.child(0)) + ")");
        emitBody(node.child(1));
        closeBrace();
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

void CSharpGenerator::openBrace(const std::string& header)
{
    line(header);
    line("{");
}

void CSharpGenerator::closeBrace()
{
    line("}");
}

void CSharpGenerator::emitBody(const AstNode* bodyNode)
{
    if (bodyNode == nullptr)
        return;
    ++indentLevel;
    names.enterScope();
    if (bodyNode->kind == AstKind::Block)
        emitStatements(*bodyNode, false);
    else
        emitStatement(*bodyNode);
    names.exitScope();
    --indentLevel;
}

void CSharpGenerator::emitIf(const AstNode& node, const std::string& prefix)
{
    openBrace(prefix + " (" + condition(*node.child(0)) + ")");
    emitBody(node.child(1));
    closeBrace();
    const AstNode* elseStatement = node.child(2);
    if (elseStatement == nullptr)
        return;
    if (elseStatement->kind == AstKind::If) {
        emitIf(*elseStatement, "else if");
        return;
    }
    openBrace("else");
    emitBody(elseStatement);
    closeBrace();
}

void CSharpGenerator::emitFor(const AstNode& node)
{
    names.enterScope();
    const std::string init = node.child(0) ? simpleStatementText(*node.child(0)) : "";
    const std::string test = condition(*node.child(1));
    const std::string update = node.child(2) ? simpleStatementText(*node.child(2)) : "";
    openBrace("for (" + init + "; " + test + "; " + update + ")");
    emitBody(node.child(3));
    closeBrace();
    names.exitScope();
}

void CSharpGenerator::emitForRange(const AstNode& node)
{
    const std::string variable = names.targetName(node.name);
    long long step = 1;
    constantInt(*node.child(2), step);

    std::string stop = expression(*node.child(1)).text;
    if (node.child(1)->kind != AstKind::Literal) {
        const std::string stopName = names.declare(node.name + "Stop", "int");
        line("int " + stopName + " = " + stop + ";");
        stop = stopName;
    }
    const std::string start = expression(*node.child(0)).text;
    const std::string counter = names.declare(node.name + "Next", "int");
    openBrace("for (int " + counter + " = " + start + "; " + counter + (step > 0 ? " < " : " > ") +
              stop + "; " + counter + " += " + std::to_string(step) + ")");
    ++indentLevel;
    line(variable + " = " + counter + ";");
    --indentLevel;
    emitBody(node.child(3));
    closeBrace();
}

void CSharpGenerator::emitPrint(const AstNode& node)
{
    const bool endsWithEndl = !node.children.empty() && node.children.back()->kind == AstKind::Endl;
    const size_t itemCount = endsWithEndl ? node.children.size() - 1 : node.children.size();
    const std::string method = endsWithEndl ? "Console.WriteLine" : "Console.Write";

    std::vector<std::string> parts;
    for (size_t i = 0; i < itemCount; ++i) {
        const AstNode& item = *node.children[i];
        if (item.kind == AstKind::Endl) {
            parts.push_back("\"\\n\"");
            continue;
        }
        const Expr text = item.type == "bool" || isFloating(item.type) ? textOf(item) : expression(item);
        parts.push_back(wrap(text.text, text.precedence, itemCount > 1 ? kAdditive + 1 : 0));
    }
    std::string argument;
    // C# adds two chars (or a char and an int) as numbers: start from "" so + joins text.
    const bool firstIsText = itemCount > 0 && (node.children[0]->kind == AstKind::Endl ||
                                               node.children[0]->type == "string" ||
                                               node.children[0]->type == "bool" ||
                                               isFloating(node.children[0]->type));
    if (parts.size() > 1 && !firstIsText)
        argument = "\"\" + ";
    for (size_t i = 0; i < parts.size(); ++i)
        argument += (i > 0 ? " + " : "") + parts[i];
    if (itemCount == 0 && !endsWithEndl)
        argument = "\"\"";
    line(method + "(" + argument + ");");
}

void CSharpGenerator::emitRead(const AstNode& node)
{
    for (const auto& target : node.children)
        line(names.targetName(target->name) + " = " + inputToken(names.typeOf(target->name)).text + ";");
}

void CSharpGenerator::emitReturn(const AstNode& node)
{
    const AstNode* value = node.child(0);
    line("Environment.Exit(" + (value ? convertedTo(*value, "int").text : std::string("0")) + ");");
}

std::string CSharpGenerator::simpleStatementText(const AstNode& node)
{
    return node.kind == AstKind::VarDecl ? declarationText(node) : assignmentText(node);
}

std::string CSharpGenerator::declarationText(const AstNode& node)
{
    const AstNode* initializer = node.child(0);
    const std::string value = initializer != nullptr ? convertedTo(*initializer, node.dataType).text
                                                     : defaultValue(node.dataType);
    const std::string name = names.declare(node.name, node.dataType);
    return node.dataType + " " + name + " = " + value;
}

std::string CSharpGenerator::assignmentText(const AstNode& node)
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
    if (targetType == "string")
        return name + " += " + textOf(*value).text;
    // C#'s x op= v converts the result back to x's type only when v itself converts to that
    // type without a cast: char += 2 or int += 1.5 are refused, so they are written out.
    const std::string& valueType = value->type;
    const bool implicitlyFits = valueType == targetType || targetType == "double" ||
                                (targetType == "float" && valueType != "double") ||
                                (targetType == "int" && (valueType == "char" || valueType == "bool"));
    const Expr amount = asNumber(*value);
    if (implicitlyFits)
        return name + " " + node.op + " " + amount.text;
    const std::string op = node.op.substr(0, 1);
    const int precedence = binaryPrecedence(op);
    return name + " = (" + targetType + ") (" + name + " " + op + " " +
           wrap(amount.text, amount.precedence, precedence + 1) + ")";
}

CSharpGenerator::Expr CSharpGenerator::expression(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Literal:    return literal(node);
    case AstKind::Variable:   return {names.targetName(node.name), kPrimary};
    case AstKind::Binary:     return binary(node);
    case AstKind::Unary:      return unary(node);
    case AstKind::Cast:       return cast(node);
    case AstKind::InputToken: return inputToken(node.dataType);
    case AstKind::InputLine:  return inputLine(node);
    default:                  return {"", kPrimary};
    }
}

CSharpGenerator::Expr CSharpGenerator::literal(const AstNode& node)
{
    const std::string value = literalValue(node);
    if (node.type == "string")
        return {"\"" + escapeText(value, '"', unicodeEscape) + "\"", kPrimary};
    if (node.type == "char")
        return {charLiteral(value), kPrimary};
    if (node.type == "bool")
        return {value == "true" ? "true" : "false", kPrimary};
    if (node.type == "float")
        return {value + "f", kPrimary};
    return {value, kPrimary};
}

// C# has no arithmetic on bool: true counts as 1, as in C++.
CSharpGenerator::Expr CSharpGenerator::asNumber(const AstNode& node)
{
    const Expr value = expression(node);
    if (node.type != "bool")
        return value;
    return {wrap(value.text, value.precedence, kUnary) + " ? 1 : 0", kConditional};
}

CSharpGenerator::Expr CSharpGenerator::asBoolean(const AstNode& node)
{
    const Expr value = expression(node);
    if (node.type == "string")
        return {wrap(value.text, value.precedence, kPrimary) + ".Length != 0", kEquality};
    if (!isNumeric(node.type))
        return value;
    return {wrap(value.text, value.precedence, kRelational) + " != 0", kEquality};
}

std::string CSharpGenerator::condition(const AstNode& node)
{
    return asBoolean(node).text;
}

CSharpGenerator::Expr CSharpGenerator::textOf(const AstNode& node)
{
    const std::string& type = node.type;
    const Expr value = expression(node);
    if (type == "string")
        return value;
    if (type == "char" || type == "int" || context.source == Language::CSharp)
        return {wrap(value.text, value.precedence, kPrimary) + ".ToString()", kPrimary};
    if (type == "bool") {
        return {wrap(value.text, value.precedence, kUnary) + " ? \"" + printedTrue(context.source) +
                    "\" : \"" + printedFalse(context.source) + "\"",
                kConditional};
    }
    use("format");
    if (type == "float")
        return {"FormatFloat(" + value.text + ")", kPrimary};
    return {"FormatNumber(" + value.text + ")", kPrimary};
}

CSharpGenerator::Expr CSharpGenerator::binary(const AstNode& node)
{
    const AstNode& left = *node.child(0);
    const AstNode& right = *node.child(1);
    const std::string& op = node.op;

    if (op == "+" && node.type == "string") {
        // C# turns an int or a char into text by itself; booleans and real numbers are written
        // the source language's way.
        auto operand = [this](const AstNode& side) {
            return side.type == "bool" || isFloating(side.type) ? textOf(side) : expression(side);
        };
        const Expr leftText = operand(left);
        const Expr rightText = operand(right);
        return {wrap(leftText.text, leftText.precedence, kAdditive) + " + " +
                    wrap(rightText.text, rightText.precedence, kAdditive + 1),
                kAdditive};
    }
    if (op == "&&" || op == "||") {
        const Expr leftValue = asBoolean(left);
        const Expr rightValue = asBoolean(right);
        const int precedence = binaryPrecedence(op);
        return {wrap(leftValue.text, leftValue.precedence, precedence) + " " + op + " " +
                    wrap(rightValue.text, rightValue.precedence, precedence + 1),
                precedence};
    }

    const bool isOrdering = op == "<" || op == ">" || op == "<=" || op == ">=";
    if (isOrdering && left.type == "string") {
        // C# has no < on strings: CompareOrdinal compares them character by character.
        return {"string.CompareOrdinal(" + expression(left).text + ", " + expression(right).text +
                    ") " + op + " 0",
                kRelational};
    }

    const bool comparesBooleans = (op == "==" || op == "!=") && left.type == "bool" &&
                                  right.type == "bool";
    const Expr leftValue = comparesBooleans ? expression(left) : asNumber(left);
    const Expr rightValue = comparesBooleans ? expression(right) : asNumber(right);
    const bool integers = (isIntegral(left.type) || left.type == "bool") &&
                          (isIntegral(right.type) || right.type == "bool");

    if (op == "real/" && integers) {
        return {"(double) " + wrap(leftValue.text, leftValue.precedence, kUnary) + " / " +
                    wrap(rightValue.text, rightValue.precedence, kMultiplicative + 1),
                kMultiplicative};
    }
    if (op == "floor/" && integers) {
        use("floor");
        return {"FloorDiv(" + leftValue.text + ", " + rightValue.text + ")", kPrimary};
    }
    if (op == "floor/") {
        return {"Math.Floor(" + wrap(leftValue.text, leftValue.precedence, kMultiplicative) + " / " +
                    wrap(rightValue.text, rightValue.precedence, kMultiplicative + 1) + ")",
                kPrimary};
    }
    if (op == "floor%") {
        use("floor");
        return {"FloorMod(" + leftValue.text + ", " + rightValue.text + ")", kPrimary};
    }
    const std::string csharpOp = op == "real/" ? "/" : op;
    const int precedence = binaryPrecedence(csharpOp);
    return {wrap(leftValue.text, leftValue.precedence, precedence) + " " + csharpOp + " " +
                wrap(rightValue.text, rightValue.precedence, precedence + 1),
            precedence};
}

CSharpGenerator::Expr CSharpGenerator::unary(const AstNode& node)
{
    const AstNode& operandNode = *node.child(0);
    const Expr value = expression(operandNode);
    const std::string operandText = wrap(value.text, value.precedence, kUnary);
    if (node.op == "!") {
        if (operandNode.type == "bool")
            return {"!" + operandText, kUnary};
        if (operandNode.type == "string")
            return {wrap(value.text, value.precedence, kPrimary) + ".Length == 0", kEquality};
        return {wrap(value.text, value.precedence, kRelational) + " == 0", kEquality};
    }
    const Expr number = asNumber(operandNode);
    const std::string numberText = wrap(number.text, number.precedence, kUnary);
    if (!numberText.empty() && numberText.front() == '-')
        return {"-(" + numberText + ")", kUnary};
    return {"-" + numberText, kUnary};
}

CSharpGenerator::Expr CSharpGenerator::cast(const AstNode& node)
{
    const AstNode& value = *node.child(0);
    const std::string& to = node.dataType;
    if (to == "string")
        return textOf(value);
    if (value.type == "string") {
        const std::string text = expression(value).text;
        if (to == "int")
            return {"int.Parse(" + text + ", CultureInfo.InvariantCulture)", kPrimary};
        return {to + ".Parse(" + text + ", NumberStyles.Float, CultureInfo.InvariantCulture)",
                kPrimary};
    }
    if (value.type == "bool")
        return asNumber(value);
    if (to == value.type)
        return expression(value);
    const Expr inner = expression(value);
    return {"(" + to + ") " + wrap(inner.text, inner.precedence, kUnary), kUnary};
}

CSharpGenerator::Expr CSharpGenerator::inputToken(const std::string& type)
{
    use("words");
    if (type == "int")    return {"ReadInt()", kPrimary};
    if (type == "double") return {"ReadDouble()", kPrimary};
    if (type == "float")  return {"ReadFloat()", kPrimary};
    if (type == "char")   return {"ReadChar()", kPrimary};
    if (type == "bool")   return {"ReadBool()", kPrimary};
    return {"ReadWord()", kPrimary};
}

CSharpGenerator::Expr CSharpGenerator::inputLine(const AstNode& node)
{
    use(readsWords ? "words" : "line");
    const AstNode* prompt = node.child(0);
    return {"ReadLine(" + (prompt ? expression(*prompt).text : std::string()) + ")", kPrimary};
}

CSharpGenerator::Expr CSharpGenerator::convertedTo(const AstNode& node, const std::string& targetType)
{
    const std::string& valueType = node.type;
    if (targetType.empty() || targetType == valueType)
        return expression(node);
    if (targetType == "bool")
        return asBoolean(node);
    if (valueType == "bool") {
        const Expr number = asNumber(node);
        if (targetType == "char")
            return {"(char) (" + number.text + ")", kUnary};
        return number;
    }
    if (targetType == "float" && valueType == "double" && node.kind == AstKind::Literal)
        return {literalValue(node) + "f", kPrimary};
    const bool needsCast = (targetType == "int" && isFloating(valueType)) ||
                           (targetType == "char" && valueType != "char") ||
                           (targetType == "float" && valueType == "double");
    if (needsCast) {
        const Expr inner = expression(node);
        return {"(" + targetType + ") " + wrap(inner.text, inner.precedence, kUnary), kUnary};
    }
    return expression(node);
}

void CSharpGenerator::line(const std::string& text)
{
    body += std::string(static_cast<size_t>(indentLevel) * 4, ' ') + text + "\n";
}
