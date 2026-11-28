// Diagnostic.h
// An error or warning produced by any stage of the compiler, with its source position.
#pragma once

#include <string>

// Translation: a problem found while writing the target program (a construct the target
// language cannot express with the same meaning).
enum class Stage { Lexical, Syntax, Semantic, Translation };
enum class Severity { Error, Warning };

struct Diagnostic {
    Stage stage = Stage::Lexical;
    Severity severity = Severity::Error;
    int line = 0;
    int column = 0;
    std::string message;
};

inline std::string stageToString(Stage stage)
{
    switch (stage) {
    case Stage::Lexical:  return "Lexical";
    case Stage::Syntax:   return "Syntax";
    case Stage::Semantic: return "Semantic";
    case Stage::Translation: return "Translation";
    }
    return "?";
}

inline std::string severityToString(Severity severity)
{
    return severity == Severity::Error ? "Error" : "Warning";
}
