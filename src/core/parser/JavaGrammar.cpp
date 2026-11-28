// JavaGrammar.cpp
// The productions of the Java grammar.
#include "GrammarData.h"

// The Java grammar. A program is one public class with a standard main method; it can
// import java.util.Scanner to read input. Terminals are the lexemes themselves ("public", ";")
// or the token classes IDENTIFIER, INT_LITERAL, FLOAT_LITERAL, STRING_LITERAL, CHAR_LITERAL.
//
// Library calls are written with IDENTIFIER for the member name (System.out.println,
// sc.nextInt(), Integer.parseInt): the grammar fixes their SHAPE, and the parser checks that
// the name is one Java knows (println, print, exit, nextInt, parseInt, equals, ...).
std::vector<Production> miniJavaProductions()
{
    std::vector<Production> program = {
        {"Program",       {"ImportList", "public", "class", "IDENTIFIER", "{", "MainMethod", "}"}},
        {"ImportList",    {"import", "IDENTIFIER", "NameRest", ";", "ImportList"}},
        {"ImportList",    {}},
        {"NameRest",      {".", "NamePart", "NameRest"}},
        {"NameRest",      {}},
        {"NamePart",      {"IDENTIFIER"}},
        {"NamePart",      {"Scanner"}},
        {"NamePart",      {"*"}},
        {"MainMethod",    {"public", "static", "void", "IDENTIFIER", "(", "String", "[", "]",
                           "IDENTIFIER", ")", "Block"}},
        {"Stmt",          {"Declaration"}},
        {"Stmt",          {"ScannerDecl"}},
        {"Stmt",          {"AssignStmt"}},
        {"Stmt",          {"IfStmt"}},
        {"Stmt",          {"WhileStmt"}},
        {"Stmt",          {"ForStmt"}},
        {"Stmt",          {"SystemStmt"}},
        {"Stmt",          {"ReturnStmt"}},
        {"Stmt",          {"Block"}},
        {"Type",          {"int"}},
        {"Type",          {"double"}},
        {"Type",          {"float"}},
        {"Type",          {"char"}},
        {"Type",          {"boolean"}},
        {"Type",          {"String"}},
        {"ScannerDecl",   {"Scanner", "IDENTIFIER", "=", "new", "Scanner", "(", "System", ".",
                           "IDENTIFIER", ")", ";"}},
        {"SystemStmt",    {"System", ".", "IDENTIFIER", "SystemTail", ";"}},
        {"SystemTail",    {".", "IDENTIFIER", "(", "ArgOpt", ")"}},   // out.println(...)
        {"SystemTail",    {"(", "Expr", ")"}},                         // exit(code)
        {"ArgOpt",        {"Expr"}},
        {"ArgOpt",        {}},
        {"ReturnStmt",    {"return", ";"}},
    };
    std::vector<Production> primary = {
        {"Primary",       {"INT_LITERAL"}},
        {"Primary",       {"FLOAT_LITERAL"}},
        {"Primary",       {"STRING_LITERAL"}},
        {"Primary",       {"CHAR_LITERAL"}},
        {"Primary",       {"true"}},
        {"Primary",       {"false"}},
        {"Primary",       {"IDENTIFIER", "MemberOpt"}},
        {"Primary",       {"LibraryClass", ".", "IDENTIFIER", "(", "Expr", ")"}},
        {"Primary",       {"(", "ParenRest"}},
        {"MemberOpt",     {".", "IDENTIFIER", "(", "ArgOpt", ")"}},    // sc.nextInt(), s.equals(t)
        {"MemberOpt",     {}},
        {"LibraryClass",  {"Integer"}},                                // Integer.parseInt(s)
        {"LibraryClass",  {"Double"}},                                 // Double.parseDouble(s)
        {"LibraryClass",  {"Float"}},                                  // Float.parseFloat(s)
        {"LibraryClass",  {"String"}},                                 // String.valueOf(x)
        {"ParenRest",     {"CastType", ")", "Unary"}},                 // (int) x
        {"ParenRest",     {"Expr", ")"}},                              // (a + b)
        {"CastType",      {"int"}},
        {"CastType",      {"double"}},
        {"CastType",      {"float"}},
        {"CastType",      {"char"}},
    };
    return joined(joined(program, cFamilySharedProductions()), primary);
}
