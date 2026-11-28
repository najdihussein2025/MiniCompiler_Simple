// LexerDfa.cpp
// Builds the lexer DFA of each language: its states, transitions and accepting token classes.
#include "LexerDfa.h"

#include <set>
#include <string>
#include <vector>

// The lexer DFA is designed by hand, one token family at a time. Every family leaves the
// common start state on its own first character(s), and no two families share a first
// character, so joining all of them at "start" keeps the automaton deterministic.
//
// A note on the "other(...)" symbols below: inside the parentheses "\n" (backslash + n) means
// the newline character, and a backslash that is not followed by 'n' means a real backslash.

// Identifiers and numbers.
//   Identifier   : letter (letter | digit)*
//   IntLiteral   : digit+
//   FloatLiteral : digit+ '.' digit+
// "dot" does not accept: "3." alone is not a number, so maximal munch falls back to "3".
// Java and C# also write float literals with a suffix: 2.5f (`floatSuffix`).
static void addWordAndNumberStates(Automaton& dfa, int start, bool floatSuffix = false)
{
    const int identifier = dfa.addState("id", true, "Identifier");
    dfa.addTransition(start, "letter", identifier);
    dfa.addTransition(identifier, "letter", identifier);
    dfa.addTransition(identifier, "digit", identifier);

    const int integer = dfa.addState("int", true, "IntLiteral");
    const int dot = dfa.addState("dot");
    const int real = dfa.addState("float", true, "FloatLiteral");
    dfa.addTransition(start, "digit", integer);
    dfa.addTransition(integer, "digit", integer);
    dfa.addTransition(integer, ".", dot);
    dfa.addTransition(dot, "digit", real);
    dfa.addTransition(real, "digit", real);
    if (floatSuffix) {
        const int suffix = dfa.addState("2.5f", true, "FloatLiteral");
        dfa.addTransition(real, "f", suffix);
        dfa.addTransition(real, "F", suffix);
    }
}

// String literal: '"' (plain char | '\' char)* '"'.
// After a backslash any character is taken as it is (that is how \" stays inside the string).
// A raw newline has no edge, so a string can never run past the end of its line.
static void addStringStates(Automaton& dfa, int start)
{
    const int body = dfa.addState("str");
    const int escape = dfa.addState("str\\");
    const int closed = dfa.addState("string", true, "StringLiteral");
    dfa.addTransition(start, "\"", body);
    dfa.addTransition(body, "\"", closed);
    dfa.addTransition(body, "\\", escape);
    dfa.addTransition(body, "other(\"\\n\\)", body);   // not quote, newline or backslash
    dfa.addTransition(escape, "other(\\n)", body);
}

// Python: a string may also be written between single quotes, 'like this'. Same shape as
// the double-quoted family, with ' as the delimiter.
static void addSingleQuotedStringStates(Automaton& dfa, int start)
{
    const int body = dfa.addState("str'");
    const int escape = dfa.addState("str'\\");
    const int closed = dfa.addState("'string'", true, "StringLiteral");
    dfa.addTransition(start, "'", body);
    dfa.addTransition(body, "'", closed);
    dfa.addTransition(body, "\\", escape);
    dfa.addTransition(body, "other('\\n\\)", body);    // not quote, newline or backslash
    dfa.addTransition(escape, "other(\\n)", body);
}

// Char literal: '\'' (plain char | '\' char) '\'' -- exactly one (possibly escaped) character.
static void addCharStates(Automaton& dfa, int start)
{
    const int open = dfa.addState("chr");
    const int escape = dfa.addState("chr\\");
    const int oneChar = dfa.addState("chr1");
    const int closed = dfa.addState("char", true, "CharLiteral");
    dfa.addTransition(start, "'", open);
    dfa.addTransition(open, "\\", escape);
    dfa.addTransition(open, "other('\\n\\)", oneChar);   // not quote, newline or backslash
    dfa.addTransition(escape, "other(\\n)", oneChar);
    dfa.addTransition(oneChar, "'", closed);
}

static void addSeparatorStates(Automaton& dfa, int start, const std::string& separators = "(){};,")
{
    const int separator = dfa.addState("sep", true, "Separator");
    for (char c : separators)
        dfa.addTransition(start, std::string(1, c), separator);
}

// Operators. A first character that can still grow into a longer operator ('<' -> "<=", "<<")
// gets its own state. Every operator that cannot grow any further ends in the shared state "op".
// '&' and '|' alone are not C++ operators, so their states are not accepting.
// Returns the id of "op" so the '/' family can reuse it for "/=".
struct OperatorPrefix {
    char first;
    std::string secondChars;   // characters that turn it into a two-character operator
    bool isOperatorAlone;
};

// The operators of C++, Java and C#.
static const std::vector<OperatorPrefix>& cFamilyOperators()
{
    static const std::vector<OperatorPrefix> prefixes = {
        {'=', "=", true},  {'!', "=", true},  {'<', "=<", true}, {'>', "=>", true},
        {'+', "=+", true}, {'-', "=-", true}, {'*', "=", true},  {'%', "=", true},
        {'&', "&", false}, {'|', "|", false},
    };
    return prefixes;
}

// The operators of Python: no ++ -- && || << >> (and, or, not are keywords); '!' only in
// "!="; "**" (power) is recognised so the parser can say it is not part of the subset.
static const std::vector<OperatorPrefix>& pythonOperators()
{
    static const std::vector<OperatorPrefix> prefixes = {
        {'=', "=", true},  {'!', "=", false}, {'<', "=", true},  {'>', "=", true},
        {'+', "=", true},  {'-', "=", true},  {'*', "=*", true}, {'%', "=", true},
    };
    return prefixes;
}

static int addOperatorStates(Automaton& dfa, int start,
                             const std::vector<OperatorPrefix>& prefixes = cFamilyOperators())
{
    const int complete = dfa.addState("op", true, "Operator");
    for (const OperatorPrefix& prefix : prefixes) {
        const std::string first(1, prefix.first);
        const int state = prefix.isOperatorAlone ? dfa.addState(first, true, "Operator")
                                                 : dfa.addState(first);
        dfa.addTransition(start, first, state);
        for (char second : prefix.secondChars)
            dfa.addTransition(state, std::string(1, second), complete);
    }
    return complete;
}

// '/' starts three different things: the division operator ("/" and "/="), a line comment
// ("//" up to the newline) and a block comment ("/*" up to the first "*/").
// In the block comment, state "/**" remembers "the last character was a star"; that single bit
// of memory is all a DFA needs to spot the closing "*/".
static void addSlashStates(Automaton& dfa, int start, int completeOperator)
{
    const int slash = dfa.addState("/", true, "Operator");
    dfa.addTransition(start, "/", slash);
    dfa.addTransition(slash, "=", completeOperator);

    const int lineComment = dfa.addState("//", true, "Comment");
    dfa.addTransition(slash, "/", lineComment);
    dfa.addTransition(lineComment, "other(\\n)", lineComment);

    const int blockBody = dfa.addState("/*");
    const int blockStar = dfa.addState("/**");
    const int blockClosed = dfa.addState("*/", true, "Comment");
    dfa.addTransition(slash, "*", blockBody);
    dfa.addTransition(blockBody, "*", blockStar);
    dfa.addTransition(blockBody, "other(*)", blockBody);
    dfa.addTransition(blockStar, "*", blockStar);
    dfa.addTransition(blockStar, "/", blockClosed);
    dfa.addTransition(blockStar, "other(*/)", blockBody);
}

// Preprocessor directive: '#' followed by everything up to (not including) the newline.
static void addDirectiveStates(Automaton& dfa, int start)
{
    const int directive = dfa.addState("dir", true, "Directive");
    dfa.addTransition(start, "#", directive);
    dfa.addTransition(directive, "other(\\n)", directive);
}

// Python's '/' family: "/" and "/=" (true division), "//" and "//=" (floor division).
// There is no comment here: a Python comment starts with '#'.
static void addPythonSlashStates(Automaton& dfa, int start, int completeOperator)
{
    const int slash = dfa.addState("/", true, "Operator");
    const int floorDivision = dfa.addState("//", true, "Operator");
    dfa.addTransition(start, "/", slash);
    dfa.addTransition(slash, "=", completeOperator);
    dfa.addTransition(slash, "/", floorDivision);
    dfa.addTransition(floorDivision, "=", completeOperator);
}

// Python comment: '#' followed by everything up to (not including) the newline.
static void addHashCommentStates(Automaton& dfa, int start)
{
    const int comment = dfa.addState("#", true, "Comment");
    dfa.addTransition(start, "#", comment);
    dfa.addTransition(comment, "other(\\n)", comment);
}

static Automaton emptyLexer(Language language)
{
    Automaton dfa;
    dfa.id = lexerDfaIdFor(language);
    dfa.name = languageName(language) + " Lexer DFA";
    dfa.language = languageName(language);
    dfa.startState = dfa.addState("start");
    return dfa;
}

Automaton buildLexerDfa()
{
    return buildLexerDfa(Language::Cpp);
}

// C++: 30 states. The order of the families fixes the state numbers shown in the GUI.
static Automaton buildCppLexerDfa()
{
    Automaton dfa = emptyLexer(Language::Cpp);
    addWordAndNumberStates(dfa, dfa.startState);
    addStringStates(dfa, dfa.startState);
    addCharStates(dfa, dfa.startState);
    addSeparatorStates(dfa, dfa.startState);
    const int completeOperator = addOperatorStates(dfa, dfa.startState);
    addSlashStates(dfa, dfa.startState, completeOperator);
    addDirectiveStates(dfa, dfa.startState);
    return dfa;
}

// Java and C# share their token classes: the C++ ones without directives, plus
// float literals with an f suffix and the separators '.', '[' and ']' (System.out.println,
// String[] args, int.Parse). Only their keyword lists differ.
static Automaton buildJavaLikeLexerDfa(Language language)
{
    Automaton dfa = emptyLexer(language);
    addWordAndNumberStates(dfa, dfa.startState, true);
    addStringStates(dfa, dfa.startState);
    addCharStates(dfa, dfa.startState);
    addSeparatorStates(dfa, dfa.startState, "(){};,.[]");
    const int completeOperator = addOperatorStates(dfa, dfa.startState);
    addSlashStates(dfa, dfa.startState, completeOperator);
    return dfa;
}

// Python: strings in either quote, '#' comments, no braces, ':' and '.' separators.
// Line breaks and indentation are not tokens of the DFA: the indentation pass that runs
// after it (PythonIndentation.cpp) turns them into NEWLINE, INDENT and DEDENT.
static Automaton buildPythonLexerDfa()
{
    Automaton dfa = emptyLexer(Language::Python);
    addWordAndNumberStates(dfa, dfa.startState);
    addStringStates(dfa, dfa.startState);
    addSingleQuotedStringStates(dfa, dfa.startState);
    addSeparatorStates(dfa, dfa.startState, "():,.");
    const int completeOperator = addOperatorStates(dfa, dfa.startState, pythonOperators());
    addPythonSlashStates(dfa, dfa.startState, completeOperator);
    addHashCommentStates(dfa, dfa.startState);
    return dfa;
}

Automaton buildLexerDfa(Language language)
{
    switch (language) {
    case Language::Cpp:    return buildCppLexerDfa();
    case Language::Java:
    case Language::CSharp: return buildJavaLikeLexerDfa(language);
    case Language::Python: return buildPythonLexerDfa();
    }
    return buildCppLexerDfa();
}

// Keywords are not states of the DFA: "int" and "integer" follow the same path and end in
// the identifier state; this table tells them apart afterwards. Library names that the
// grammars use as fixed words (cout, System, Console, print, ...) are listed too: in a
// subset they are reserved, so a program cannot redefine them.
static const std::set<std::string>& keywordSet(Language language)
{
    static const std::set<std::string> cpp = {
        "int", "float", "double", "char", "bool", "string",
        "if", "else", "while", "for", "return",
        "cout", "cin", "endl", "true", "false",
        "using", "namespace", "std", "main",
    };
    static const std::set<std::string> java = {
        "int", "float", "double", "char", "boolean", "String",
        "if", "else", "while", "for", "return", "true", "false",
        "import", "public", "class", "static", "void", "new",
        "System", "Scanner", "Integer", "Double", "Float",
    };
    static const std::set<std::string> csharp = {
        "int", "float", "double", "char", "bool", "string",
        "if", "else", "while", "for", "return", "true", "false",
        "using", "public", "class", "static", "void",
        "Console", "Convert", "Environment",
    };
    static const std::set<std::string> python = {
        "if", "elif", "else", "while", "for", "in", "and", "or", "not", "True", "False",
        "pass", "import", "print", "input", "int", "float", "str", "range", "exit",
    };
    switch (language) {
    case Language::Cpp:    return cpp;
    case Language::Java:   return java;
    case Language::CSharp: return csharp;
    case Language::Python: return python;
    }
    return cpp;
}

bool isKeyword(const std::string& word)
{
    return isKeyword(Language::Cpp, word);
}

bool isKeyword(Language language, const std::string& word)
{
    return keywordSet(language).count(word) > 0;
}

std::vector<std::string> keywords(Language language)
{
    const std::set<std::string>& set = keywordSet(language);
    return std::vector<std::string>(set.begin(), set.end());
}
