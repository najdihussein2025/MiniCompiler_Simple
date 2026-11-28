// Unit tests for the Java generator: one or more checks per translation rule, plus one whole
// program compared with the exact Java text expected.
// Each AST is analysed first, because the generator relies on the types it writes.
// runCodegenTests() returns the number of failed checks.

#include "ast_builders.h"
#include "core/codegen/JavaGenerator.h"
#include "core/semantic/SemanticAnalyzer.h"

#include <iostream>
#include <string>
#include <vector>

static void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAIL [codegen] " << what << "\n";
        ++failures;
    }
}

static std::string translate(AstPtr body)
{
    AstPtr program = makeProgram(std::move(body));
    std::vector<Diagnostic> diagnostics;
    SemanticAnalyzer analyzer;
    if (!analyzer.analyze(*program, diagnostics))
        return "(semantic errors: " + diagnostics[0].message + ")";
    return JavaGenerator().generate(*program);
}

static bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

static void expectJava(AstPtr body, const std::string& snippet, int& failures)
{
    const std::string java = translate(std::move(body));
    check(contains(java, snippet), "expected Java to contain: " + snippet + "\n----\n" + java, failures);
}

static void expectJava(AstPtr body, const std::vector<std::string>& snippets, int& failures)
{
    const std::string java = translate(std::move(body));
    for (const std::string& snippet : snippets)
        check(contains(java, snippet), "expected Java to contain: " + snippet + "\n----\n" + java, failures);
}

// A block with one declared variable of each kind used below, then `statement`.
static AstPtr withVariables(AstPtr statement)
{
    AstPtr block = makeBlock(makeDecl("int", "n", makeInt("2")), makeDecl("double", "d", makeDouble("7.5")),
                             makeDecl("bool", "flag", makeBool(true)), makeDecl("float", "f", makeDouble("1.5")),
                             makeDecl("string", "s", makeString("ab")), makeDecl("string", "t", makeString("cd")));
    add(*block, std::move(statement));
    return block;
}

static void testTypesAndLiterals(int& failures)
{
    expectJava(makeBlock(makeDecl("int", "a", makeInt("1")), makeDecl("char", "c", makeChar("'z'")),
                         makeDecl("double", "d", makeDouble("2.5")), makeDecl("bool", "b", makeBool(true)),
                         makeDecl("string", "s", makeString("hi"))),
               {"int a = 1;", "char c = 'z';", "double d = 2.5;", "boolean b = true;", "String s = \"hi\";"},
               failures);
    expectJava(makeBlock(makeDecl("float", "f", makeDouble("2.5")), makeDecl("float", "g", makeUnary("-", makeDouble("2.5"))),
                         makeDecl("float", "h", makeInt("3"))),
               {"float f = 2.5f;", "float g = -2.5f;", "float h = 3;"}, failures);
    // Java needs a starting value before a variable is read; C++ string starts empty.
    expectJava(makeBlock(makeDecl("int", "a"), makeDecl("string", "s"), makeDecl("bool", "b"),
                         makeDecl("char", "c"), makeDecl("double", "d")),
               {"int a = 0;", "String s = \"\";", "boolean b = false;", "char c = '\\0';", "double d = 0;"},
               failures);
}

static void testNarrowingAndBoolConversions(int& failures)
{
    expectJava(makeBlock(makeDecl("int", "x", makeDouble("3.7"))), "int x = (int) (3.7);", failures);
    expectJava(withVariables(makeAssign("n", "=", makeVar("d"))), "n = (int) (d);", failures);
    expectJava(withVariables(makeAssign("f", "=", makeVar("d"))), "f = (float) (d);", failures);
    expectJava(withVariables(makeDecl("char", "c", makeBinary("+", makeChar("'a'"), makeVar("n")))),
               "char c = (char) ('a' + n);", failures);
    expectJava(makeBlock(makeDecl("bool", "b", makeInt("1"))), "boolean b = 1 != 0;", failures);
    expectJava(withVariables(makeDecl("int", "k", makeVar("flag"))), "int k = flag ? 1 : 0;", failures);
    expectJava(withVariables(makeDecl("double", "e", makeVar("n"))), "double e = n;", failures);
}

static void testConditions(int& failures)
{
    expectJava(withVariables(makeIf(makeVar("n"), makeBlock())), "if (n != 0) {", failures);
    expectJava(withVariables(makeDecl("bool", "z", makeUnary("!", makeVar("n")))), "boolean z = n == 0;", failures);
    expectJava(withVariables(makeWhile(makeBinary("&&", makeVar("n"), makeVar("flag")), makeAssign("n", "--"))),
               "while (n != 0 && flag) {", failures);
    expectJava(withVariables(makeDecl("bool", "z", makeUnary("!", makeVar("flag")))), "boolean z = !flag;", failures);
    // Java has no ordering on boolean, so a bool compared with a number becomes 1 or 0.
    expectJava(withVariables(makeIf(makeBinary("<", makeVar("flag"), makeInt("2")), makeBlock())),
               "if ((flag ? 1 : 0) < 2) {", failures);
    expectJava(withVariables(makeIf(makeBinary("==", makeVar("flag"), makeBool(false)), makeBlock())),
               "if (flag == false) {", failures);
}

static void testOutput(int& failures)
{
    expectJava(withVariables(makePrint(makeVar("n"), makeString(" "), makeVar("s"), makeEndl())),
               "System.out.println(n + \" \" + s);", failures);
    expectJava(withVariables(makePrint(makeVar("n"), makeVar("n"))), "System.out.print(\"\" + n + n);", failures);
    expectJava(withVariables(makePrint(makeVar("n"), makeEndl(), makeVar("n"), makeEndl())),
               "System.out.println(n + \"\\n\" + n);", failures);
    expectJava(withVariables(makePrint(makeBinary("+", makeVar("n"), makeInt("1")))),
               "System.out.print(\"\" + (n + 1));", failures);
    expectJava(withVariables(makePrint(makeVar("flag"))), "System.out.print(\"\" + (flag ? 1 : 0));", failures);
    expectJava(withVariables(makePrint(makeVar("d"), makeEndl())),
               {"System.out.println(formatNumber(d));", "private static String formatNumber(double value) {",
                "new BigDecimal(value).round(new MathContext(6", "rounded.toPlainString()", "e+",
                "import java.math.BigDecimal;", "return 1 / value < 0 ? \"-0\" : \"0\";"},
               failures);
    expectJava(makeBlock(makePrint(makeEndl())), "System.out.println();", failures);
    expectJava(makeBlock(makePrint(makeString("a"), makeEndl(), makeEndl())),
               "System.out.println(\"a\" + \"\\n\");", failures);

    const std::string plain = translate(makeBlock(makePrint(makeString("x"))));
    check(!contains(plain, "formatNumber") && !contains(plain, "import"),
          "no helper and no imports when nothing needs them:\n" + plain, failures);
}

static void testInput(int& failures)
{
    AstPtr block = makeBlock(makeDecl("int", "a"), makeDecl("float", "b"), makeDecl("double", "c"),
                             makeDecl("string", "d"), makeDecl("bool", "e"), makeDecl("char", "g"),
                             makeRead("a", "b"));
    add(*block, makeRead("c", "d"));
    add(*block, makeRead("e", "g"));
    expectJava(std::move(block),
               {"import java.util.Scanner;", "Scanner input = new Scanner(System.in).useLocale(Locale.US);",
                "a = input.nextInt();\n", "b = input.nextFloat();", "c = input.nextDouble();",
                "d = input.next();", "e = input.nextInt() != 0;", "g = input.findWithinHorizon(\"\\\\S\", 0).charAt(0);"},
               failures);
    const std::string noInput = translate(makeBlock(makePrint(makeInt("1"))));
    check(!contains(noInput, "Scanner"), "no Scanner without cin", failures);
}

static void testReturn(int& failures)
{
    const std::string finalZero = translate(makeBlock(makePrint(makeInt("1")), makeReturn(makeInt("0"))));
    check(!contains(finalZero, "System.exit") && !contains(finalZero, "return"),
          "final return 0 is omitted:\n" + finalZero, failures);
    expectJava(makeBlock(makeIf(makeBool(true), makeReturn(makeInt("0"))), makePrint(makeInt("1"))),
               "System.exit(0);", failures);
    expectJava(makeBlock(makeReturn(makeInt("3"))), "System.exit(3);", failures);
    expectJava(makeBlock(makeReturn(makeDouble("2.9"))), "System.exit((int) (2.9));", failures);
}

static void testStatements(int& failures)
{
    expectJava(withVariables(makeBlock(makeAssign("n", "++"), makeAssign("n", "+=", makeInt("2")),
                                       makeAssign("n", "*=", makeDouble("1.5")))),
               {"n++;", "n += 2;", "n *= 1.5;"}, failures);
    expectJava(withVariables(makeFor(makeDecl("int", "i", makeInt("0")), makeBinary("<", makeVar("i"), makeVar("n")),
                                     makeAssign("i", "++"), makePrint(makeVar("i")))),
               "        for (int i = 0; i < n; i++) {\n            System.out.print(\"\" + i);\n        }\n",
               failures);
    expectJava(withVariables(makeDecl("string", "u", makeBinary("+", makeString("a"), makeVar("s")))),
               "String u = \"a\" + s;", failures);
    expectJava(withVariables(makeDecl("bool", "same", makeBinary("==", makeVar("s"), makeVar("t")))),
               "boolean same = s.equals(t);", failures);
    expectJava(withVariables(makeDecl("bool", "differ", makeBinary("!=", makeVar("s"), makeVar("t")))),
               "boolean differ = !s.equals(t);", failures);
    // A lone statement as a body still gets braces; else-if chains stay flat.
    expectJava(withVariables(makeIf(makeVar("flag"), makeAssign("n", "=", makeInt("1")),
                                    makeIf(makeVar("n"), makeAssign("n", "=", makeInt("2")),
                                           makeAssign("n", "=", makeInt("3"))))),
               "        if (flag) {\n            n = 1;\n        } else if (n != 0) {\n            n = 2;\n"
               "        } else {\n            n = 3;\n        }\n",
               failures);
    // Constant loop conditions are hidden from javac's reachability check; others are not.
    expectJava(withVariables(makeWhile(makeInt("1"), makeAssign("n", "++"))),
               "while (Boolean.valueOf(1 != 0)) {", failures);
    expectJava(withVariables(makeWhile(makeBool(false), makeAssign("n", "++"))),
               "while (Boolean.valueOf(false)) {", failures);
    expectJava(withVariables(makeWhile(makeVar("flag"), makeAssign("n", "++"))), "while (flag) {", failures);
}

static void testPrecedence(int& failures)
{
    AstPtr rightNested = makeBinary("-", makeVar("n"), makeBinary("-", makeVar("n"), makeInt("1")));
    expectJava(withVariables(makeAssign("n", "=", std::move(rightNested))), "n = n - (n - 1);", failures);
    AstPtr leftNested = makeBinary("-", makeBinary("-", makeVar("n"), makeVar("n")), makeInt("1"));
    expectJava(withVariables(makeAssign("n", "=", std::move(leftNested))), "n = n - n - 1;", failures);
    AstPtr grouped = makeBinary("*", makeBinary("+", makeVar("n"), makeInt("1")), makeVar("n"));
    expectJava(withVariables(makeAssign("n", "=", std::move(grouped))), "n = (n + 1) * n;", failures);
    AstPtr natural = makeBinary("+", makeVar("n"), makeBinary("*", makeInt("2"), makeVar("n")));
    expectJava(withVariables(makeAssign("n", "=", std::move(natural))), "n = n + 2 * n;", failures);
    AstPtr doubleMinus = makeUnary("-", makeUnary("-", makeVar("n")));
    expectJava(withVariables(makeAssign("n", "=", std::move(doubleMinus))), "n = -(-n);", failures);
    AstPtr notOfAnd = makeUnary("!", makeBinary("&&", makeVar("flag"), makeVar("flag")));
    expectJava(withVariables(makeAssign("flag", "=", std::move(notOfAnd))), "flag = !(flag && flag);", failures);
}

static void testNames(int& failures)
{
    // Java forbids a local that hides another local, so the inner x is renamed.
    expectJava(makeBlock(makeDecl("int", "x", makeInt("1")),
                         makeBlock(makeDecl("int", "x", makeInt("2")), makePrint(makeVar("x"))),
                         makePrint(makeVar("x"))),
               {"int x_2 = 2;", "System.out.print(\"\" + x_2);", "System.out.print(\"\" + x);"}, failures);
    // Sibling blocks do not see each other, so no rename is needed there.
    expectJava(makeBlock(makeBlock(makeDecl("int", "y", makeInt("1")), makePrint(makeVar("y"))),
                         makeBlock(makeDecl("int", "y", makeInt("2")), makePrint(makeVar("y")))),
               "            int y = 2;", failures);
    expectJava(makeBlock(makeDecl("int", "new", makeInt("1")), makeDecl("int", "input", makeInt("2")),
                         makeDecl("int", "args", makeInt("3")), makePrint(makeVar("new"), makeVar("input"))),
               {"int new_ = 1;", "int input_ = 2;", "int args_ = 3;", "\"\" + new_ + input_"}, failures);
}

// The example program must translate to exactly this text.
static void testWholeProgram(int& failures)
{
    AstPtr body = makeBlock(makeDecl("int", "count", makeInt("0")), makeDecl("float", "total", makeInt("0")),
                            makeDecl("string", "name"), makeRead("name"));
    AstPtr loopBody = makeBlock(makeAssign("total", "+=", makeBinary("*", makeVar("i"), makeDouble("1.5"))),
                                makeAssign("count", "++"));
    add(*body, makeFor(makeDecl("int", "i", makeInt("1")), makeBinary("<=", makeVar("i"), makeInt("5")),
                       makeAssign("i", "++"), std::move(loopBody)));
    AstPtr test = makeBinary("&&", makeBinary(">", makeVar("total"), makeInt("10")),
                             makeBinary("==", makeVar("count"), makeInt("5")));
    AstPtr greeting = makePrint(makeString("Hello "), makeVar("name"), makeString(", total = "),
                                makeVar("total"), makeEndl());
    add(*body, makeIf(std::move(test), makeBlock(std::move(greeting)),
                      makeBlock(makePrint(makeString("small"), makeEndl()))));
    add(*body, makeWhile(makeBinary(">", makeVar("count"), makeInt("0")), makeAssign("count", "--")));
    add(*body, makeReturn(makeInt("0")));

    const std::string expected =
        "import java.util.Locale;\n"
        "import java.util.Scanner;\n"
        "import java.math.BigDecimal;\n"
        "import java.math.MathContext;\n"
        "import java.math.RoundingMode;\n"
        "\n"
        "public class Main {\n"
        "    public static void main(String[] args) {\n"
        "        Scanner input = new Scanner(System.in).useLocale(Locale.US);\n"
        "        int count = 0;\n"
        "        float total = 0;\n"
        "        String name = \"\";\n"
        "        name = input.next();\n"
        "        for (int i = 1; i <= 5; i++) {\n"
        "            total += i * 1.5;\n"
        "            count++;\n"
        "        }\n"
        "        if (total > 10 && count == 5) {\n"
        "            System.out.println(\"Hello \" + name + \", total = \" + formatNumber(total));\n"
        "        } else {\n"
        "            System.out.println(\"small\");\n"
        "        }\n"
        "        while (count > 0) {\n"
        "            count--;\n"
        "        }\n"
        "    }\n"
        "\n"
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
        "    }\n"
        "}\n";
    const std::string actual = translate(std::move(body));
    check(actual == expected, "whole program\n---- expected\n" + expected + "---- actual\n" + actual, failures);
}

int runCodegenTests()
{
    int failures = 0;
    testTypesAndLiterals(failures);
    testNarrowingAndBoolConversions(failures);
    testConditions(failures);
    testOutput(failures);
    testInput(failures);
    testReturn(failures);
    testStatements(failures);
    testPrecedence(failures);
    testNames(failures);
    testWholeProgram(failures);
    return failures;
}
