// CSharpGrammar.cpp
// The productions of the C# grammar.
#include "GrammarData.h"

// The C# grammar. A program is "using System;" and one class with a static Main method
// (void Main, or int Main returning the exit code). Input is Console.ReadLine(), converted
// with int.Parse / double.Parse / Convert.ToInt32.
// As in Java, library member names are IDENTIFIERs checked by the parser
// (Console.WriteLine, Environment.Exit, int.Parse, x.ToString(), s.Equals(t), ...).
std::vector<Production> miniCSharpProductions()
{
    std::vector<Production> program = {
        {"Program",        {"UsingList", "ClassModifiers", "class", "IDENTIFIER", "{", "MainMethod", "}"}},
        {"UsingList",      {"using", "IDENTIFIER", ";", "UsingList"}},
        {"UsingList",      {}},
        {"ClassModifiers", {"public", "ClassModifiers"}},
        {"ClassModifiers", {"static", "ClassModifiers"}},
        {"ClassModifiers", {}},
        {"MainMethod",     {"MainAccess", "static", "MainType", "IDENTIFIER", "(", "MainParams", ")", "Block"}},
        {"MainAccess",     {"public"}},
        {"MainAccess",     {}},
        {"MainType",       {"void"}},
        {"MainType",       {"int"}},
        {"MainParams",     {"string", "[", "]", "IDENTIFIER"}},
        {"MainParams",     {}},
        {"Stmt",           {"Declaration"}},
        {"Stmt",           {"AssignStmt"}},
        {"Stmt",           {"IfStmt"}},
        {"Stmt",           {"WhileStmt"}},
        {"Stmt",           {"ForStmt"}},
        {"Stmt",           {"ConsoleStmt"}},
        {"Stmt",           {"ExitStmt"}},
        {"Stmt",           {"ReturnStmt"}},
        {"Stmt",           {"Block"}},
        {"Type",           {"int"}},
        {"Type",           {"double"}},
        {"Type",           {"float"}},
        {"Type",           {"char"}},
        {"Type",           {"bool"}},
        {"Type",           {"string"}},
        {"ConsoleStmt",    {"Console", ".", "IDENTIFIER", "(", "ArgOpt", ")", ";"}},   // Write, WriteLine
        {"ExitStmt",       {"Environment", ".", "IDENTIFIER", "(", "Expr", ")", ";"}}, // Exit(code)
        {"ArgOpt",         {"Expr"}},
        {"ArgOpt",         {}},
        {"ReturnStmt",     {"return", "ReturnValue", ";"}},
        {"ReturnValue",    {"Expr"}},
        {"ReturnValue",    {}},
    };
    std::vector<Production> primary = {
        {"Primary",        {"INT_LITERAL"}},
        {"Primary",        {"FLOAT_LITERAL"}},
        {"Primary",        {"STRING_LITERAL"}},
        {"Primary",        {"CHAR_LITERAL"}},
        {"Primary",        {"true"}},
        {"Primary",        {"false"}},
        {"Primary",        {"IDENTIFIER", "MemberOpt"}},
        {"Primary",        {"NumberType", ".", "IDENTIFIER", "(", "Expr", ")"}},    // int.Parse(s)
        {"Primary",        {"Convert", ".", "IDENTIFIER", "(", "Expr", ")"}},       // Convert.ToInt32(s)
        {"Primary",        {"Console", ".", "IDENTIFIER", "(", ")"}},               // Console.ReadLine()
        {"Primary",        {"(", "ParenRest"}},
        {"MemberOpt",      {".", "IDENTIFIER", "(", "ArgOpt", ")"}},                // x.ToString(), s.Equals(t)
        {"MemberOpt",      {}},
        {"NumberType",     {"int"}},
        {"NumberType",     {"double"}},
        {"NumberType",     {"float"}},
        {"ParenRest",      {"CastType", ")", "Unary"}},                             // (int) x
        {"ParenRest",      {"Expr", ")"}},
        {"CastType",       {"int"}},
        {"CastType",       {"double"}},
        {"CastType",       {"float"}},
        {"CastType",       {"char"}},
    };
    return joined(joined(program, cFamilySharedProductions()), primary);
}
