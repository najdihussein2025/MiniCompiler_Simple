// Unit tests for semantic analysis: the scoped symbol table, every error and warning rule
// (each with a case that must trigger it and one that must not), and the types written into
// the expression nodes. runSemanticTests() returns the number of failed checks.

#include "ast_builders.h"
#include "core/semantic/SemanticAnalyzer.h"

#include <iostream>
#include <string>
#include <vector>

static void check(bool ok, const std::string& what, int& failures)
{
    if (!ok) {
        std::cout << "FAIL [semantic] " << what << "\n";
        ++failures;
    }
}

// The outcome of analysing one program, kept together so a test can look at all of it.
struct Analysis {
    bool ok = false;
    std::vector<Diagnostic> diagnostics;
    std::vector<Symbol> symbols;
};

static Analysis analyzeBody(AstPtr body)
{
    AstPtr program = makeProgram(std::move(body));
    SemanticAnalyzer analyzer;
    Analysis result;
    result.ok = analyzer.analyze(*program, result.diagnostics);
    result.symbols = analyzer.symbols().allSymbols();
    return result;
}

static int count(const Analysis& analysis, Severity severity)
{
    int total = 0;
    for (const Diagnostic& diagnostic : analysis.diagnostics) {
        if (diagnostic.severity == severity)
            ++total;
    }
    return total;
}

static bool has(const Analysis& analysis, Severity severity, const std::string& message)
{
    for (const Diagnostic& diagnostic : analysis.diagnostics) {
        if (diagnostic.severity == severity && diagnostic.message == message &&
            diagnostic.stage == Stage::Semantic)
            return true;
    }
    return false;
}

// All diagnostics on one line each, printed when a check fails.
static std::string listing(const Analysis& analysis)
{
    std::string text;
    for (const Diagnostic& diagnostic : analysis.diagnostics)
        text += "\n      " + severityToString(diagnostic.severity) + " line " +
                std::to_string(diagnostic.line) + ": " + diagnostic.message;
    return text.empty() ? "\n      (no diagnostics)" : text;
}

static void expectError(const Analysis& analysis, const std::string& message, int& failures)
{
    check(!analysis.ok && has(analysis, Severity::Error, message),
          "expected error \"" + message + "\", got:" + listing(analysis), failures);
}

static void expectNoErrors(const Analysis& analysis, const std::string& what, int& failures)
{
    check(analysis.ok && count(analysis, Severity::Error) == 0,
          what + ": expected no errors, got:" + listing(analysis), failures);
}

// Prints the variable so it does not also produce an "unused" warning.
static AstPtr use(const std::string& name)
{
    return makePrint(makeVar(name));
}

static void testSymbolTable(int& failures)
{
    SymbolTable table;
    table.enterScope();
    check(table.depth() == 0, "depth is 0 after the first enterScope", failures);

    Symbol outer;
    outer.name = "x";
    outer.type = "int";
    check(table.declare(outer), "first declaration of x succeeds", failures);
    check(!table.declare(outer), "second declaration of x in the same scope fails", failures);

    table.enterScope();
    Symbol inner = outer;
    inner.type = "string";
    check(table.declare(inner), "x may be declared again in an inner scope", failures);
    check(table.lookup("x") != nullptr && table.lookup("x")->type == "string",
          "lookup finds the innermost x", failures);
    check(table.lookup("x")->scopeDepth == 1, "inner x has scope depth 1", failures);

    table.exitScope();
    check(table.lookup("x") != nullptr && table.lookup("x")->type == "int",
          "after leaving the block the outer x is visible again", failures);
    check(table.lookup("y") == nullptr, "unknown name gives nullptr", failures);
    check(table.allSymbols().size() == 2, "history keeps both x symbols", failures);
}

static void testUndeclared(int& failures)
{
    expectError(analyzeBody(makeBlock(makeAssign("total", "=", makeInt("5")))),
                "'total' is not declared", failures);

    // An undeclared variable inside an expression is reported once, without follow-up errors.
    const Analysis cascade = analyzeBody(makeBlock(
        makeDecl("string", "s", makeBinary("+", makeVar("y"), makeInt("1")))));
    check(count(cascade, Severity::Error) == 1 && has(cascade, Severity::Error, "'y' is not declared"),
          "undeclared variable does not cascade:" + listing(cascade), failures);

    expectError(analyzeBody(makeBlock(makeRead("missing"))), "'missing' is not declared", failures);
    expectNoErrors(analyzeBody(makeBlock(makeDecl("int", "total", makeInt("0")),
                                         makeAssign("total", "=", makeInt("5")), use("total"))),
                   "declared variable", failures);
}

static void testRedeclaration(int& failures)
{
    expectError(analyzeBody(makeBlock(makeDecl("int", "x", makeInt("1"), 3),
                                      makeDecl("double", "x", makeInt("2"), 5), use("x"))),
                "'x' is already declared in this scope (line 3)", failures);

    // Shadowing in an inner block is allowed, and so is reusing a name in sibling blocks.
    expectNoErrors(analyzeBody(makeBlock(
                       makeDecl("int", "x", makeInt("1")), use("x"),
                       makeBlock(makeDecl("string", "x", makeString("a")), use("x")),
                       makeBlock(makeDecl("bool", "x", makeBool(true)), use("x")))),
                   "shadowing and sibling blocks", failures);
}

static void testForScope(int& failures)
{
    auto loop = [] {
        return makeFor(makeDecl("int", "i", makeInt("0")),
                       makeBinary("<", makeVar("i"), makeInt("3")),
                       makeAssign("i", "++"), makePrint(makeVar("i")));
    };
    // The loop variable is gone after the loop, so it can be declared again...
    expectNoErrors(analyzeBody(makeBlock(loop(), makeDecl("int", "i", makeInt("9")), use("i"))),
                   "for variable redeclared after the loop", failures);
    // ...and using it after the loop is an error.
    expectError(analyzeBody(makeBlock(loop(), makeAssign("i", "=", makeInt("1")))),
                "'i' is not declared", failures);

    const Analysis analysis = analyzeBody(makeBlock(loop()));
    check(analysis.symbols.size() == 1 && analysis.symbols[0].scopeDepth == 1,
          "for variable lives in a scope around the loop (depth 1)", failures);

    // As in C++, the outermost block of the body cannot declare the loop variable again,
    // but a block nested deeper may hide it.
    auto loopWithBody = [](AstPtr body) {
        return makeFor(makeDecl("int", "i", makeInt("0"), 2), makeBinary("<", makeVar("i"), makeInt("3")),
                       makeAssign("i", "++"), std::move(body));
    };
    expectError(analyzeBody(makeBlock(loopWithBody(makeBlock(makeDecl("int", "i", makeInt("1"), 3), use("i"))))),
                "'i' is already declared in this scope (line 2)", failures);
    expectNoErrors(analyzeBody(makeBlock(loopWithBody(makeBlock(makeBlock(makeDecl("int", "i", makeInt("1")),
                                                                          use("i")))))),
                   "loop variable hidden in a nested block", failures);
}

static void testAssignmentTypes(int& failures)
{
    expectError(analyzeBody(makeBlock(makeDecl("int", "count", makeString("hi")), use("count"))),
                "Cannot assign a string to 'count' of type int", failures);
    expectError(analyzeBody(makeBlock(makeDecl("string", "s"), makeAssign("s", "=", makeInt("5")),
                                      use("s"))),
                "Cannot assign an int to 's' of type string", failures);
    expectError(analyzeBody(makeBlock(makeDecl("bool", "b", makeString("yes")), use("b"))),
                "Cannot assign a string to 'b' of type bool", failures);

    // numeric <- numeric, numeric <- bool and bool <- numeric are allowed, as in C++.
    expectNoErrors(analyzeBody(makeBlock(
                       makeDecl("int", "x", makeBool(true)), makeDecl("bool", "b", makeInt("1")),
                       makeDecl("double", "d", makeChar("'a'")), makeDecl("string", "s", makeString("ok")),
                       makePrint(makeVar("x"), makeVar("b"), makeVar("d"), makeVar("s")))),
                   "compatible assignments", failures);
}

static void testArithmetic(int& failures)
{
    auto withStrings = [](AstPtr statement) {
        AstPtr block = makeBlock(makeDecl("string", "s", makeString("a")),
                                 makeDecl("string", "t", makeString("b")));
        add(*block, std::move(statement));
        return analyzeBody(std::move(block));
    };
    expectError(withStrings(makePrint(makeBinary("-", makeVar("s"), makeVar("t")))),
                "Operator '-' cannot be applied to a string", failures);
    expectError(withStrings(makePrint(makeBinary("+", makeVar("s"), makeInt("1")))),
                "Operator '+' cannot join a string and an int (in C++ '+' joins two strings, it "
                "does not turn numbers into text)", failures);
    expectNoErrors(withStrings(makePrint(makeBinary("+", makeVar("s"), makeVar("t")))),
                   "string + string", failures);

    expectError(analyzeBody(makeBlock(makePrint(makeBinary("*", makeBool(true), makeInt("2"))))),
                "Operator '*' cannot be applied to a bool", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeBinary("%", makeInt("7"), makeDouble("2.0"))))),
                "Operator '%' needs integer operands, but got a double", failures);
    expectNoErrors(analyzeBody(makeBlock(makePrint(makeBinary("%", makeInt("7"), makeChar("'a'"))))),
                   "int % char", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeUnary("-", makeString("x"))))),
                "Operator '-' cannot be applied to a string", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeUnary("!", makeString("x"))))),
                "Operator '!' cannot be applied to a string", failures);
}

static void testComparisons(int& failures)
{
    expectError(analyzeBody(makeBlock(makePrint(makeBinary("<", makeString("a"), makeInt("1"))))),
                "Cannot compare a string with an int using '<'", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeBinary("==", makeInt("1"), makeString("a"))))),
                "Cannot compare an int with a string using '=='", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeBinary("<", makeString("a"), makeString("b"))))),
                "Strings can only be compared with == and !=, not '<'", failures);
    expectNoErrors(analyzeBody(makeBlock(makePrint(makeBinary("!=", makeString("a"), makeString("b"))))),
                   "string != string", failures);
    expectNoErrors(analyzeBody(makeBlock(makePrint(makeBinary("<", makeBool(true), makeDouble("1.5"))))),
                   "bool < double", failures);
    expectError(analyzeBody(makeBlock(makePrint(makeBinary("&&", makeString("a"), makeBool(true))))),
                "Operator '&&' cannot be applied to a string", failures);
}

static void testConditions(int& failures)
{
    expectError(analyzeBody(makeBlock(makeIf(makeString("abc"), makeBlock()))),
                "The condition of 'if' must be bool or numeric, not string", failures);
    expectError(analyzeBody(makeBlock(makeWhile(makeString("abc"), makeBlock()))),
                "The condition of 'while' must be bool or numeric, not string", failures);
    expectNoErrors(analyzeBody(makeBlock(makeDecl("int", "n", makeInt("3")),
                                         makeWhile(makeVar("n"), makeAssign("n", "--")))),
                   "int as a condition", failures);
}

static void testStringAndBoolUpdates(int& failures)
{
    auto withString = [](AstPtr statement) {
        AstPtr block = makeBlock(makeDecl("string", "name", makeString("a")));
        add(*block, std::move(statement));
        return analyzeBody(std::move(block));
    };
    expectError(withString(makeAssign("name", "++")),
                "Operator '++' cannot be applied to string 'name'", failures);
    expectError(withString(makeAssign("name", "-=", makeString("a"))),
                "Operator '-=' cannot be applied to string 'name'", failures);
    expectError(withString(makeAssign("name", "+=", makeInt("1"))),
                "Operator '+=' on string 'name' needs a string value, not an int", failures);
    expectNoErrors(withString(makeAssign("name", "+=", makeString("b"))), "string += string", failures);

    expectError(analyzeBody(makeBlock(makeDecl("bool", "flag", makeBool(false)),
                                      makeAssign("flag", "++"))),
                "Operator '++' cannot be applied to bool 'flag'", failures);
    expectError(analyzeBody(makeBlock(makeDecl("int", "n", makeInt("0")),
                                      makeAssign("n", "*=", makeString("x")))),
                "Cannot use a string with '*=' on 'n' of type int", failures);
    expectNoErrors(analyzeBody(makeBlock(makeDecl("bool", "flag"), makeRead("flag"), use("flag"))),
                   "cin into a bool", failures);
}

static void testReturn(int& failures)
{
    expectError(analyzeBody(makeBlock(makeReturn(makeString("done")))),
                "main must return a numeric value, not a string", failures);
    expectError(analyzeBody(makeBlock(makeReturn(makeBool(true)))),
                "main must return a numeric value, not a bool", failures);
    expectNoErrors(analyzeBody(makeBlock(makeReturn(makeInt("0")))), "return 0", failures);
    expectNoErrors(analyzeBody(makeBlock(makeReturn(makeDouble("1.5")))), "return 1.5", failures);
}

static void testWarnings(int& failures)
{
    const std::string uninitialized = "'x' is used before it is assigned a value";
    const Analysis unset = analyzeBody(makeBlock(makeDecl("int", "x"), use("x"), use("x")));
    check(unset.ok && has(unset, Severity::Warning, uninitialized) && count(unset, Severity::Warning) == 1,
          "use before assignment warned once:" + listing(unset), failures);
    const Analysis readFirst = analyzeBody(makeBlock(makeDecl("int", "x"), makeRead("x"), use("x")));
    check(count(readFirst, Severity::Warning) == 0, "no warning after cin:" + listing(readFirst), failures);
    const Analysis assigned = analyzeBody(makeBlock(makeDecl("int", "x"),
                                                    makeAssign("x", "=", makeInt("1")), use("x")));
    check(count(assigned, Severity::Warning) == 0, "no warning after assignment:" + listing(assigned), failures);

    const Analysis narrowing = analyzeBody(makeBlock(makeDecl("int", "x", makeDouble("3.7")), use("x")));
    check(narrowing.ok && has(narrowing, Severity::Warning,
                              "Narrowing conversion from double to int in 'x' (the fractional part is lost)"),
          "narrowing double -> int:" + listing(narrowing), failures);
    const Analysis widening = analyzeBody(makeBlock(makeDecl("double", "d", makeInt("3")), use("d")));
    check(count(widening, Severity::Warning) == 0, "int -> double is not narrowing", failures);

    const Analysis unused = analyzeBody(makeBlock(makeDecl("int", "spare", makeInt("1"), 4)));
    check(unused.ok && has(unused, Severity::Warning, "'spare' is declared but never used") &&
              unused.diagnostics[0].line == 4,
          "unused variable warning on its declaration line:" + listing(unused), failures);
    const Analysis usedOnce = analyzeBody(makeBlock(makeDecl("int", "spare", makeInt("1")), use("spare")));
    check(count(usedOnce, Severity::Warning) == 0, "used variable gives no warning", failures);
}

static void testAllErrorsReported(int& failures)
{
    const Analysis analysis = analyzeBody(makeBlock(makeAssign("a", "=", makeInt("1")),
                                                    makeDecl("int", "n", makeString("x")),
                                                    makeAssign("b", "=", makeInt("2"))));
    check(!analysis.ok && count(analysis, Severity::Error) == 3,
          "analysis continues after an error and reports all three:" + listing(analysis), failures);
}

static void testSymbolFlags(int& failures)
{
    const Analysis analysis = analyzeBody(makeBlock(
        makeDecl("int", "a", makeInt("1"), 2), makeDecl("int", "b", nullptr, 3), use("a"),
        makeBlock(makeDecl("char", "c", makeChar("'z'"), 5))));
    check(analysis.symbols.size() == 3, "three symbols recorded", failures);
    if (analysis.symbols.size() != 3)
        return;
    const Symbol& a = analysis.symbols[0];
    const Symbol& b = analysis.symbols[1];
    const Symbol& c = analysis.symbols[2];
    check(a.initialized && a.used && a.scopeDepth == 0 && a.line == 2, "a: initialised, used, depth 0", failures);
    check(!b.initialized && !b.used && b.line == 3, "b: neither initialised nor used", failures);
    check(c.type == "char" && c.scopeDepth == 1 && c.initialized && !c.used, "c: char in depth 1", failures);
}

// Analyses `print expression` and returns the type written into the expression node.
static std::string typeOf(AstPtr expression)
{
    AstNode* raw = expression.get();
    AstPtr program = makeProgram(makeBlock(
        makeDecl("int", "i", makeInt("1")), makeDecl("char", "c", makeChar("'a'")),
        makeDecl("float", "f", makeDouble("1.5")), makeDecl("double", "d", makeDouble("2.5")),
        makeDecl("string", "s", makeString("x")), makePrint(std::move(expression))));
    std::vector<Diagnostic> diagnostics;
    SemanticAnalyzer analyzer;
    analyzer.analyze(*program, diagnostics);
    return raw->type;
}

static void expectType(AstPtr expression, const std::string& expected, const std::string& what,
                       int& failures)
{
    const std::string actual = typeOf(std::move(expression));
    check(actual == expected, "type of " + what + ": expected " + expected + ", got " + actual, failures);
}

static void testExpressionTypes(int& failures)
{
    expectType(makeInt("4"), "int", "4", failures);
    expectType(makeDouble("4.0"), "double", "4.0", failures);
    expectType(makeLiteral("2.5", "float"), "double", "2.5 (C++ literal without f is double)", failures);
    expectType(makeChar("'q'"), "char", "'q'", failures);
    expectType(makeString("q"), "string", "\"q\"", failures);
    expectType(makeBool(false), "bool", "false", failures);
    expectType(makeVar("f"), "float", "f", failures);
    expectType(makeVar("nope"), "error", "undeclared variable", failures);
    expectType(makeBinary("/", makeVar("i"), makeInt("2")), "int", "i / 2", failures);
    expectType(makeBinary("+", makeVar("c"), makeInt("1")), "int", "c + 1", failures);
    expectType(makeBinary("+", makeVar("c"), makeVar("c")), "int", "c + c", failures);
    expectType(makeBinary("*", makeVar("f"), makeVar("i")), "float", "f * i", failures);
    expectType(makeBinary("*", makeVar("f"), makeVar("d")), "double", "f * d", failures);
    expectType(makeBinary("+", makeVar("s"), makeVar("s")), "string", "s + s", failures);
    expectType(makeBinary("<=", makeVar("i"), makeVar("d")), "bool", "i <= d", failures);
    expectType(makeBinary("||", makeVar("i"), makeBool(true)), "bool", "i || true", failures);
    expectType(makeUnary("-", makeVar("c")), "int", "-c", failures);
    expectType(makeUnary("-", makeVar("f")), "float", "-f", failures);
    expectType(makeUnary("!", makeVar("i")), "bool", "!i", failures);

    // Inner nodes are annotated too, not only the root of the expression.
    AstPtr sum = makeBinary("+", makeVar("i"), makeBinary("*", makeVar("d"), makeInt("2")));
    AstNode* product = sum->child(1);
    AstNode* two = product->child(1);
    AstPtr program = makeProgram(makeBlock(makeDecl("int", "i", makeInt("1")),
                                           makeDecl("double", "d", makeDouble("2.5")),
                                           makePrint(std::move(sum))));
    std::vector<Diagnostic> diagnostics;
    SemanticAnalyzer analyzer;
    analyzer.analyze(*program, diagnostics);   // `program` keeps the nodes alive for the check
    check(product->type == "double" && two->type == "int", "inner expression nodes annotated", failures);
}

int runSemanticTests()
{
    int failures = 0;
    testSymbolTable(failures);
    testUndeclared(failures);
    testRedeclaration(failures);
    testForScope(failures);
    testAssignmentTypes(failures);
    testArithmetic(failures);
    testComparisons(failures);
    testConditions(failures);
    testStringAndBoolUpdates(failures);
    testReturn(failures);
    testWarnings(failures);
    testAllErrorsReported(failures);
    testSymbolFlags(failures);
    testExpressionTypes(failures);
    return failures;
}
