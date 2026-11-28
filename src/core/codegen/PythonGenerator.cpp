// PythonGenerator.cpp
// Syntax-directed translation to Python 3, one rule per AST node kind. The types found by
// semantic analysis decide every conversion (see PythonGenerator.h for the list).

#include "PythonGenerator.h"

#include <cstdlib>

using namespace codegen;

namespace {

// Python operator precedence, lowest first.
const int kConditional = 1;
const int kOr = 2;
const int kAnd = 3;
const int kNot = 4;
const int kComparison = 5;
const int kAdditive = 7;
const int kMultiplicative = 8;
const int kUnary = 9;
const int kPrimary = 11;

std::string wrap(const std::string& text, int precedence, int minimumPrecedence)
{
    return precedence < minimumPrecedence ? "(" + text + ")" : text;
}

bool isComparison(const std::string& op)
{
    return op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=";
}

std::string defaultValue(const std::string& type)
{
    if (type == "bool")   return "False";
    if (type == "string") return "\"\"";
    if (type == "char")   return "\"\\x00\"";
    if (type == "double" || type == "float") return "0.0";
    return "0";
}

const std::set<std::string>& reservedNames()
{
    static const std::set<std::string> names = {
        // keywords
        "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class",
        "continue", "def", "del", "elif", "else", "except", "finally", "for", "from", "global",
        "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return",
        "try", "while", "with", "yield", "match", "case", "type",
        // built-ins and modules the generated code calls
        "print", "input", "int", "float", "str", "bool", "chr", "ord", "abs", "range", "len",
        "sys", "struct", "exit", "round", "min", "max",
        // the helpers
        "_div", "_mod", "_f32", "_next_char", "_pending", "_read_word", "_read_int",
        "_read_float", "_read_char", "_read_bool", "_read_line", "_digits", "_place_point",
        "_scientific", "_fmt", "_fmt_float", "_fmt_number"};
    return names;
}

std::string hexEscape(unsigned char byte)
{
    const char* digits = "0123456789abcdef";
    return std::string("\\x") + digits[byte >> 4] + digits[byte & 15];
}

std::string pythonString(const std::string& bytes)
{
    return "\"" + escapeText(bytes, '"', hexEscape) + "\"";
}

// Is this decimal number exactly a 32-bit float? (Then it needs no rounding.)
bool exactFloat(const std::string& digits)
{
    const double value = std::strtod(digits.c_str(), nullptr);
    return static_cast<double>(static_cast<float>(value)) == value;
}

const char* const kDivisionHelpers =
    "def _div(a, b):\n"
    "    \"\"\"Integer division of C++, Java and C#: rounds toward zero (Python's // rounds down).\"\"\"\n"
    "    quotient = abs(a) // abs(b)\n"
    "    return quotient if (a < 0) == (b < 0) else -quotient\n"
    "\n\n"
    "def _mod(a, b):\n"
    "    \"\"\"Remainder of C++, Java and C#: has the sign of a (Python's % has the sign of b).\"\"\"\n"
    "    return a - b * _div(a, b)\n";

const char* const kFloatHelper =
    "def _f32(value):\n"
    "    \"\"\"Rounds to a 32-bit float, like a float variable of C++, Java or C#.\"\"\"\n"
    "    return struct.unpack(\"f\", struct.pack(\"f\", value))[0]\n";

const char* const kWordHelpers =
    "_pending = \"\"\n"
    "\n\n"
    "def _next_char():\n"
    "    \"\"\"The next character of the input (\"\" at the end).\"\"\"\n"
    "    global _pending\n"
    "    if _pending != \"\":\n"
    "        char, _pending = _pending, \"\"\n"
    "        return char\n"
    "    return sys.stdin.read(1)\n"
    "\n\n"
    "def _read_word():\n"
    "    \"\"\"The next word of the input, like cin >> word or Scanner.next().\"\"\"\n"
    "    global _pending\n"
    "    char = _next_char()\n"
    "    while char != \"\" and char.isspace():\n"
    "        char = _next_char()\n"
    "    word = \"\"\n"
    "    while char != \"\" and not char.isspace():\n"
    "        word += char\n"
    "        char = _next_char()\n"
    "    _pending = char\n"
    "    return word\n"
    "\n\n"
    "def _read_int():\n"
    "    return int(_read_word())\n"
    "\n\n"
    "def _read_float():\n"
    "    return float(_read_word())\n"
    "\n\n"
    "def _read_bool():\n"
    "    return int(_read_word()) != 0\n"
    "\n\n"
    "def _read_char():\n"
    "    \"\"\"The next character that is not a blank, like cin >> c.\"\"\"\n"
    "    char = _next_char()\n"
    "    while char != \"\" and char.isspace():\n"
    "        char = _next_char()\n"
    "    return char\n"
    "\n\n"
    "def _read_line(prompt=\"\"):\n"
    "    \"\"\"The rest of the current line, sharing the input with _read_word.\"\"\"\n"
    "    print(prompt, end=\"\", flush=True)\n"
    "    text = \"\"\n"
    "    char = _next_char()\n"
    "    while char != \"\" and char != \"\\n\":\n"
    "        text += char\n"
    "        char = _next_char()\n"
    "    return text[:-1] if text.endswith(\"\\r\") else text\n";

// The shortest digits that read back as the same number (as Java and C# print them).
const char* const kDigitHelpers =
    "def _digits(value, is_float):\n"
    "    \"\"\"The fewest significant digits that read back as value (value > 0), and the\n"
    "    power of ten of the first digit.\"\"\"\n"
    "    for precision in range(17):\n"
    "        text = \"%.*e\" % (precision, value)\n"
    "        back = _f32(float(text)) if is_float else float(text)\n"
    "        if back == value:\n"
    "            break\n"
    "    mantissa, exponent = text.split(\"e\")\n"
    "    digits = mantissa.replace(\".\", \"\").rstrip(\"0\") or \"0\"\n"
    "    return digits, int(exponent)\n"
    "\n\n"
    "def _place_point(digits, exponent, point_zero):\n"
    "    \"\"\"'1234' with exponent 1 is '12.34'; point_zero writes '12.0' rather than '12'.\"\"\"\n"
    "    if exponent >= 0:\n"
    "        whole = digits[:exponent + 1].ljust(exponent + 1, \"0\")\n"
    "        fraction = digits[exponent + 1:]\n"
    "    else:\n"
    "        whole = \"0\"\n"
    "        fraction = \"0\" * (-exponent - 1) + digits\n"
    "    if fraction == \"\":\n"
    "        return whole + \".0\" if point_zero else whole\n"
    "    return whole + \".\" + fraction\n"
    "\n\n"
    "def _scientific(digits, exponent, point_zero, marker, plus_sign, exponent_digits):\n"
    "    text = digits[0]\n"
    "    if len(digits) > 1:\n"
    "        text += \".\" + digits[1:]\n"
    "    elif point_zero:\n"
    "        text += \".0\"\n"
    "    sign = \"-\" if exponent < 0 else (\"+\" if plus_sign else \"\")\n"
    "    return text + marker + sign + str(abs(exponent)).rjust(exponent_digits, \"0\")\n";

const char* const kCppFormat =
    "def _fmt(value):\n"
    "    \"\"\"How C++ prints a double: 6 significant digits, like printf(\"%g\").\"\"\"\n"
    "    return \"%g\" % value\n";

const char* const kJavaFormat =
    "def _fmt_number(value, is_float):\n"
    "    \"\"\"How Java prints a double or a float: the fewest digits that identify it, plain\n"
    "    from 0.001 to 10**7 ('10.0'), otherwise like '1.0E7'.\"\"\"\n"
    "    if value != value:\n"
    "        return \"NaN\"\n"
    "    if value in (float(\"inf\"), float(\"-inf\")):\n"
    "        return \"Infinity\" if value > 0 else \"-Infinity\"\n"
    "    if value == 0:\n"
    "        return \"-0.0\" if str(value).startswith(\"-\") else \"0.0\"\n"
    "    digits, exponent = _digits(abs(value), is_float)\n"
    "    sign = \"-\" if value < 0 else \"\"\n"
    "    if -3 <= exponent < 7:\n"
    "        return sign + _place_point(digits, exponent, True)\n"
    "    return sign + _scientific(digits, exponent, True, \"E\", False, 1)\n"
    "\n\n"
    "def _fmt(value):\n"
    "    return _fmt_number(value, False)\n"
    "\n\n"
    "def _fmt_float(value):\n"
    "    return _fmt_number(value, True)\n";

const char* const kCSharpFormat =
    "def _fmt_number(value, is_float):\n"
    "    \"\"\"How C# prints a double or a float: the fewest digits that identify it, no '.0',\n"
    "    plain for exponents -4 to 16 (-4 to 8 for a float), otherwise like '1E+17'.\"\"\"\n"
    "    if value != value:\n"
    "        return \"NaN\"\n"
    "    if value in (float(\"inf\"), float(\"-inf\")):\n"
    "        return \"Infinity\" if value > 0 else \"-Infinity\"\n"
    "    if value == 0:\n"
    "        return \"-0\" if str(value).startswith(\"-\") else \"0\"\n"
    "    digits, exponent = _digits(abs(value), is_float)\n"
    "    sign = \"-\" if value < 0 else \"\"\n"
    "    if -4 <= exponent < (9 if is_float else 17):\n"
    "        return sign + _place_point(digits, exponent, False)\n"
    "    return sign + _scientific(digits, exponent, False, \"E\", True, 2)\n"
    "\n\n"
    "def _fmt(value):\n"
    "    return _fmt_number(value, False)\n"
    "\n\n"
    "def _fmt_float(value):\n"
    "    return _fmt_number(value, True)\n";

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

} // namespace

std::string PythonGenerator::generate(const AstNode& program, const GenerationContext& generationContext,
                                      std::vector<Diagnostic>& diagnosticsOut)
{
    context = generationContext;
    diagnostics = &diagnosticsOut;
    names = LocalNames(LocalNames::Policy::RenameIfVisible, reservedNames());
    helpers.clear();
    body.clear();
    indentLevel = 0;
    readsWords = usesWordInput(program);

    names.enterScope();
    emitStatements(mainBody(program), true);
    names.exitScope();

    std::string code;
    if (helpers.count("f32") || helpers.count("format"))
        code += "import struct\n";
    if (helpers.count("sys") || helpers.count("words"))
        code += "import sys\n";
    const std::string helperText = helperCode();
    if (!code.empty())
        code += "\n\n";
    if (!helperText.empty())
        code += helperText + "\n\n";
    code += body.empty() ? "pass\n" : body;
    return code;
}

std::string PythonGenerator::helperCode() const
{
    std::string code;
    auto add = [&code](const char* text) {
        if (!code.empty())
            code += "\n\n";
        code += text;
    };
    if (helpers.count("division"))
        add(kDivisionHelpers);
    if (helpers.count("f32") || (helpers.count("format") && context.source != Language::Cpp))
        add(kFloatHelper);
    if (helpers.count("words"))
        add(kWordHelpers);
    if (helpers.count("format")) {
        if (context.source == Language::Cpp) {
            add(kCppFormat);
        } else {
            add(kDigitHelpers);
            add(context.source == Language::Java ? kJavaFormat : kCSharpFormat);
        }
    }
    return code;
}

void PythonGenerator::emitStatements(const AstNode& block, bool dropFinalReturnZero)
{
    const size_t count = block.children.size();
    for (size_t i = 0; i < count; ++i) {
        const AstNode& statement = *block.children[i];
        if (dropFinalReturnZero && i + 1 == count && isReturnZero(statement))
            continue;
        emitStatement(statement);
    }
}

void PythonGenerator::emitStatement(const AstNode& node)
{
    switch (node.kind) {
    case AstKind::Block:
        // Python has no block scope: a nested block's statements are simply written in place
        // (its variables were renamed if they would hide outer ones).
        names.enterScope();
        emitStatements(node, false);
        names.exitScope();
        break;
    case AstKind::VarDecl:  emitDeclaration(node); break;
    case AstKind::Assign:   emitAssignment(node); break;
    case AstKind::If:       emitIf(node, "if"); break;
    case AstKind::While:    emitWhile(node); break;
    case AstKind::For:      emitFor(node); break;
    case AstKind::ForRange: emitForRange(node); break;
    case AstKind::Print:    emitPrint(node); break;
    case AstKind::Read:     emitRead(node); break;
    case AstKind::Return:   emitReturn(node); break;
    default:
        break;
    }
}

// The indented body of if / while / else; "pass" when it would be empty.
void PythonGenerator::emitSuite(const AstNode* bodyNode)
{
    ++indentLevel;
    const size_t before = body.size();
    if (bodyNode != nullptr) {
        names.enterScope();
        if (bodyNode->kind == AstKind::Block)
            emitStatements(*bodyNode, false);
        else
            emitStatement(*bodyNode);
        names.exitScope();
    }
    if (body.size() == before)
        line("pass");
    --indentLevel;
}

void PythonGenerator::emitIf(const AstNode& node, const std::string& keyword)
{
    line(keyword + " " + asBoolean(*node.child(0)).text + ":");
    emitSuite(node.child(1));
    const AstNode* elseStatement = node.child(2);
    if (elseStatement == nullptr)
        return;
    if (elseStatement->kind == AstKind::If) {
        emitIf(*elseStatement, "elif");
        return;
    }
    line("else:");
    emitSuite(elseStatement);
}

void PythonGenerator::emitWhile(const AstNode& node)
{
    line("while " + asBoolean(*node.child(0)).text + ":");
    emitSuite(node.child(1));
}

// for (init; condition; update) body   becomes   init / while condition: body; update
// (the subsets have no 'continue', so the update always runs at the end of the body).
void PythonGenerator::emitFor(const AstNode& node)
{
    names.enterScope();
    if (const AstNode* init = node.child(0))
        emitStatement(*init);
    line("while " + asBoolean(*node.child(1)).text + ":");
    ++indentLevel;
    names.enterScope();
    if (const AstNode* loopBody = node.child(3)) {
        if (loopBody->kind == AstKind::Block)
            emitStatements(*loopBody, false);
        else
            emitStatement(*loopBody);
    }
    names.exitScope();
    if (const AstNode* update = node.child(2))
        emitStatement(*update);
    --indentLevel;
    names.exitScope();
}

void PythonGenerator::emitForRange(const AstNode& node)
{
    long long step = 1;
    constantInt(*node.child(2), step);
    std::string arguments = expression(*node.child(0)).text + ", " + expression(*node.child(1)).text;
    if (step != 1)
        arguments += ", " + std::to_string(step);
    line("for " + names.targetName(node.name) + " in range(" + arguments + "):");
    emitSuite(node.child(3));
}

void PythonGenerator::emitPrint(const AstNode& node)
{
    const bool endsWithEndl = !node.children.empty() && node.children.back()->kind == AstKind::Endl;
    const size_t itemCount = endsWithEndl ? node.children.size() - 1 : node.children.size();
    std::string arguments;
    for (size_t i = 0; i < itemCount; ++i) {
        if (!arguments.empty())
            arguments += ", ";
        const AstNode& item = *node.children[i];
        arguments += item.kind == AstKind::Endl ? "\"\\n\"" : printItem(item);
    }
    std::string options;
    if (itemCount > 1)
        options += ", sep=\"\"";
    if (!endsWithEndl)
        options += ", end=\"\"";
    if (arguments.empty() && !options.empty())
        options = options.substr(2);
    line("print(" + arguments + options + ")");
}

// print() writes str(value): fine for text, ints and chars; booleans and real numbers are
// written by the source language's rules.
std::string PythonGenerator::printItem(const AstNode& node)
{
    if (context.source != Language::Python && (node.type == "bool" || isFloating(node.type)))
        return textOf(node).text;
    return expression(node).text;
}

void PythonGenerator::emitRead(const AstNode& node)
{
    for (const auto& target : node.children) {
        AstNode token;
        token.kind = AstKind::InputToken;
        token.dataType = names.typeOf(target->name);
        token.type = token.dataType;
        line(names.targetName(target->name) + " = " + inputToken(token).text);
    }
}

void PythonGenerator::emitReturn(const AstNode& node)
{
    use("sys");
    const AstNode* value = node.child(0);
    line("sys.exit(" + (value ? convertedTo(*value, "int").text : std::string("0")) + ")");
}

void PythonGenerator::emitDeclaration(const AstNode& node)
{
    const AstNode* initializer = node.child(0);
    const std::string value = initializer != nullptr ? convertedTo(*initializer, node.dataType).text
                                                     : defaultValue(node.dataType);
    const std::string name = names.declare(node.name, node.dataType);
    line(name + " = " + value);
}

// Compound assignments are written out (x = x + v) whenever Python's own operator would give
// another type or another rounding: an int stays an int, a char stays a one-letter string.
void PythonGenerator::emitAssignment(const AstNode& node)
{
    const std::string name = names.targetName(node.name);
    const std::string type = names.typeOf(node.name);
    const AstNode* value = node.child(0);

    if (node.op == "=") {
        line(name + " = " + convertedTo(*value, type).text);
        return;
    }
    if (type == "string") {
        line(name + " += " + textOf(*value).text);
        return;
    }

    std::string op = node.op.substr(0, 1);
    Expr amount = value != nullptr ? asNumber(*value) : Expr{"1", kPrimary};
    std::string amountType = value != nullptr ? value->type : "int";
    if (amountType == "char" || amountType == "bool")
        amountType = "int";

    const Expr current = type == "char" ? Expr{"ord(" + name + ")", kPrimary} : Expr{name, kPrimary};
    const std::string currentType = type == "char" ? "int" : type;
    const bool integers = isIntegral(currentType) && isIntegral(amountType);
    std::string resultType = currentType == "double" || amountType == "double" ? "double"
                             : currentType == "float" || amountType == "float" ? "float"
                                                                               : "int";

    Expr result;
    if (op == "/" && integers) {
        use("division");
        result = {"_div(" + current.text + ", " + amount.text + ")", kPrimary};
    } else if (op == "%") {
        use("division");
        result = {"_mod(" + current.text + ", " + amount.text + ")", kPrimary};
    } else {
        const int precedence = op == "+" || op == "-" ? kAdditive : kMultiplicative;
        result = {current.text + " " + op + " " + wrap(amount.text, amount.precedence, precedence + 1),
                  precedence};
    }
    result = roundedIfFloat(result, resultType);

    // x += 1 stays short when it already means the same as x = x + 1.
    if (type == resultType && type != "float" && !(op == "/" && integers) && op != "%") {
        line(name + " " + op + "= " + amount.text);
        return;
    }
    line(name + " = " + convertedTo(result, resultType, type).text);
}

PythonGenerator::Expr PythonGenerator::expression(const AstNode& node)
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

PythonGenerator::Expr PythonGenerator::literal(const AstNode& node)
{
    const std::string value = literalValue(node);
    if (node.type == "string" || node.type == "char")
        return {pythonString(value), kPrimary};
    if (node.type == "bool")
        return {value == "true" ? "True" : "False", kPrimary};
    if (node.type == "float" && !exactFloat(value)) {
        use("f32");
        return {"_f32(" + value + ")", kPrimary};
    }
    return {value, kPrimary};
}

PythonGenerator::Expr PythonGenerator::asNumber(const AstNode& node)
{
    if (node.type == "char")
        return {"ord(" + expression(node).text + ")", kPrimary};
    return expression(node);
}

PythonGenerator::Expr PythonGenerator::roundedIfFloat(const Expr& value, const std::string& type)
{
    if (type != "float")
        return value;
    use("f32");
    return {"_f32(" + value.text + ")", kPrimary};
}

PythonGenerator::Expr PythonGenerator::binary(const AstNode& node)
{
    const AstNode& left = *node.child(0);
    const AstNode& right = *node.child(1);
    const std::string& op = node.op;

    if (op == "&&" || op == "||") {
        const Expr leftValue = asBoolean(left);
        const Expr rightValue = asBoolean(right);
        const int precedence = op == "&&" ? kAnd : kOr;
        return {wrap(leftValue.text, leftValue.precedence, precedence) +
                    (op == "&&" ? " and " : " or ") +
                    wrap(rightValue.text, rightValue.precedence, precedence + 1),
                precedence};
    }

    if (op == "+" && node.type == "string") {
        const Expr leftText = textOf(left);
        const Expr rightText = textOf(right);
        return {wrap(leftText.text, leftText.precedence, kAdditive) + " + " +
                    wrap(rightText.text, rightText.precedence, kAdditive + 1),
                kAdditive};
    }

    if (isComparison(op)) {
        // A char compared with a number is compared by its code; two chars or two strings
        // compare as text, which gives the same order.
        const bool byCode = (left.type == "char") != (right.type == "char");
        const Expr leftValue = byCode ? asNumber(left) : expression(left);
        const Expr rightValue = byCode ? asNumber(right) : expression(right);
        // In Python a < b < c is a chain; the C-family meaning needs the parentheses.
        return {wrap(leftValue.text, leftValue.precedence, kComparison + 1) + " " + op + " " +
                    wrap(rightValue.text, rightValue.precedence, kComparison + 1),
                kComparison};
    }

    const Expr leftValue = asNumber(left);
    const Expr rightValue = asNumber(right);
    const bool integers = (isIntegral(left.type) || left.type == "bool") &&
                          (isIntegral(right.type) || right.type == "bool");

    if (op == "/" && integers) {
        use("division");
        return {"_div(" + leftValue.text + ", " + rightValue.text + ")", kPrimary};
    }
    if (op == "%") {
        use("division");
        return {"_mod(" + leftValue.text + ", " + rightValue.text + ")", kPrimary};
    }
    std::string pythonOp = op;
    if (op == "real/")
        pythonOp = "/";
    else if (op == "floor/")
        pythonOp = "//";
    else if (op == "floor%")
        pythonOp = "%";

    const int precedence = pythonOp == "+" || pythonOp == "-" ? kAdditive : kMultiplicative;
    const Expr result = {wrap(leftValue.text, leftValue.precedence, precedence) + " " + pythonOp +
                             " " + wrap(rightValue.text, rightValue.precedence, precedence + 1),
                         precedence};
    return roundedIfFloat(result, node.type);
}

PythonGenerator::Expr PythonGenerator::unary(const AstNode& node)
{
    const AstNode& operandNode = *node.child(0);
    if (node.op == "!") {
        const Expr value = asBoolean(operandNode);
        return {"not " + wrap(value.text, value.precedence, kNot), kNot};
    }
    const Expr value = asNumber(operandNode);
    return {"-" + wrap(value.text, value.precedence, kUnary), kUnary};
}

PythonGenerator::Expr PythonGenerator::cast(const AstNode& node)
{
    const AstNode& value = *node.child(0);
    const std::string& to = node.dataType;
    if (to == "string")
        return textOf(value);
    if (value.type == "string") {
        const std::string text = expression(value).text;
        if (to == "int")
            return {"int(" + text + ")", kPrimary};
        return roundedIfFloat({"float(" + text + ")", kPrimary}, to);
    }
    return convertedTo(value, to);
}

PythonGenerator::Expr PythonGenerator::inputToken(const AstNode& node)
{
    use("words");
    use("sys");
    const std::string& type = node.dataType;
    if (type == "int")    return {"_read_int()", kPrimary};
    if (type == "double") return {"_read_float()", kPrimary};
    if (type == "float")  return roundedIfFloat({"_read_float()", kPrimary}, "float");
    if (type == "char")   return {"_read_char()", kPrimary};
    if (type == "bool")   return {"_read_bool()", kPrimary};
    return {"_read_word()", kPrimary};
}

PythonGenerator::Expr PythonGenerator::inputLine(const AstNode& node)
{
    const AstNode* prompt = node.child(0);
    const std::string promptText = prompt != nullptr ? expression(*prompt).text : "";
    if (readsWords) {
        use("words");
        use("sys");
        return {"_read_line(" + promptText + ")", kPrimary};
    }
    return {"input(" + promptText + ")", kPrimary};
}

// A real True/False: Python's `and` and `or` return one of their operands, so a number used
// as a condition is compared with zero explicitly.
PythonGenerator::Expr PythonGenerator::asBoolean(const AstNode& node)
{
    const Expr value = expression(node);
    if (node.type == "bool")
        return value;
    if (node.type == "char")
        return {"ord(" + value.text + ") != 0", kComparison};
    if (node.type == "string")
        return {wrap(value.text, value.precedence, kComparison + 1) + " != \"\"", kComparison};
    return {wrap(value.text, value.precedence, kComparison + 1) + " != 0", kComparison};
}

PythonGenerator::Expr PythonGenerator::textOf(const AstNode& node)
{
    const std::string& type = node.type;
    const Expr value = expression(node);
    if (type == "string" || type == "char")
        return value;
    if (type == "int" || context.source == Language::Python)
        return {"str(" + value.text + ")", kPrimary};
    if (type == "bool") {
        return {"\"" + printedTrue(context.source) + "\" if " +
                    wrap(value.text, value.precedence, kConditional + 1) + " else \"" +
                    printedFalse(context.source) + "\"",
                kConditional};
    }
    use("format");
    if (type == "float" && context.source != Language::Cpp)
        return {"_fmt_float(" + value.text + ")", kPrimary};
    return {"_fmt(" + value.text + ")", kPrimary};
}

PythonGenerator::Expr PythonGenerator::convertedTo(const AstNode& node, const std::string& targetType)
{
    // 0.0 or 2.5 is already a 32-bit float: no rounding needed.
    if (targetType == "float" && node.kind == AstKind::Literal && isFloating(node.type) &&
        exactFloat(literalValue(node)))
        return literal(node);
    return convertedTo(expression(node), node.type, targetType);
}

// The value written so that it has the variable's type: Python would otherwise let an int
// variable hold 2.5, or a char variable hold 66.
PythonGenerator::Expr PythonGenerator::convertedTo(const Expr& value, const std::string& valueType,
                                                   const std::string& targetType)
{
    if (targetType.empty() || targetType == valueType)
        return value;
    const Expr number = valueType == "char" ? Expr{"ord(" + value.text + ")", kPrimary} : value;
    if (targetType == "int") {
        if (valueType == "char")
            return number;
        if (valueType == "bool")
            return {"int(" + value.text + ")", kPrimary};
        return {"int(" + value.text + ")", kPrimary};   // truncates toward zero, as a C cast
    }
    if (targetType == "char") {
        if (isFloating(valueType))
            return {"chr(int(" + value.text + "))", kPrimary};
        return {"chr(" + value.text + ")", kPrimary};
    }
    if (targetType == "double")
        return {"float(" + number.text + ")", kPrimary};
    if (targetType == "float") {
        use("f32");
        return {"_f32(" + number.text + ")", kPrimary};
    }
    if (targetType == "bool")
        return {wrap(number.text, number.precedence, kComparison + 1) + " != 0", kComparison};
    return value;
}

void PythonGenerator::line(const std::string& text)
{
    body += std::string(static_cast<size_t>(indentLevel) * 4, ' ') + text + "\n";
}
