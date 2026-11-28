// Frontend.cpp
// Chooses the lexer steps and the parser that match the source language.
#include "Frontend.h"

#include "lexer/Lexer.h"
#include "lexer/PythonIndentation.h"
#include "parser/CSharpParser.h"
#include "parser/JavaParser.h"
#include "parser/Parser.h"
#include "parser/PythonParser.h"

std::vector<Token> tokenizeSource(Language language, const Automaton& dfa, const std::string& source,
                                  std::vector<Diagnostic>& diagnostics)
{
    Lexer lexer(dfa, language);
    std::vector<Token> tokens = lexer.tokenize(source, diagnostics);
    if (language == Language::Python)
        tokens = addPythonLayoutTokens(tokens, source, diagnostics);
    return tokens;
}

ParseResult parseSource(Language language, const std::vector<Token>& tokens,
                        std::vector<Diagnostic>& diagnostics)
{
    switch (language) {
    case Language::Cpp: {
        Parser parser(tokens);
        return parser.parse(diagnostics);
    }
    case Language::Java: {
        JavaParser parser(tokens);
        return parser.parse(diagnostics);
    }
    case Language::CSharp: {
        CSharpParser parser(tokens);
        return parser.parse(diagnostics);
    }
    case Language::Python: {
        PythonParser parser(tokens);
        return parser.parse(diagnostics);
    }
    }
    return {};
}
