// Escapes.h
// Escape sequences inside string and char literals ("\n", "\x41", "\101", ...). The lexer DFA
// accepts any character after a backslash; these helpers say what the sequence means, so the
// semantic analysis can reject the ones C++ does not know and the Java generator can rewrite
// the ones Java does not know (Java has no \a, \v, \? or \x).
#pragma once

#include <cstddef>
#include <string>

struct EscapeSequence {
    std::size_t length = 0;   // characters used, the backslash included ("\x41" -> 4)
    int value = 0;            // the character code it stands for
    std::string problem;      // empty when the sequence is valid C++
};

// Reads the escape sequence whose backslash is text[start].
EscapeSequence readEscape(const std::string& text, std::size_t start);

// The first invalid escape sequence of a literal (quotes included), or "" when all are valid.
std::string firstEscapeProblem(const std::string& literal);

// The same literal written with escapes that Java understands and that mean the same thing.
std::string toJavaEscapes(const std::string& literal);
