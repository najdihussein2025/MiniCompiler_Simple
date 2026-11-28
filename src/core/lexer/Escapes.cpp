// Escapes.cpp
// Escape sequences inside string and character literals (\n, \t, \", ...).
#include "Escapes.h"

namespace {

// The one-letter escapes of C++ and the character each one stands for.
int simpleEscapeValue(char letter)
{
    switch (letter) {
    case 'n':  return '\n';
    case 't':  return '\t';
    case 'r':  return '\r';
    case 'b':  return '\b';
    case 'f':  return '\f';
    case 'v':  return '\v';
    case 'a':  return '\a';
    case '\\': return '\\';
    case '\'': return '\'';
    case '"':  return '"';
    case '?':  return '?';
    default:   return -1;
    }
}

int hexDigitValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool isOctalDigit(char c)
{
    return c >= '0' && c <= '7';
}

// \ooo: one to three octal digits. \xhh...: every hex digit that follows (C++ takes them all).
EscapeSequence readNumericEscape(const std::string& text, std::size_t start)
{
    EscapeSequence escape;
    std::size_t pos = start + 1;
    if (isOctalDigit(text[pos])) {
        while (pos < text.size() && pos < start + 4 && isOctalDigit(text[pos]))
            escape.value = escape.value * 8 + (text[pos++] - '0');
    } else {
        ++pos;   // the 'x'
        while (pos < text.size() && hexDigitValue(text[pos]) >= 0) {
            if (escape.value <= 0xFF)
                escape.value = escape.value * 16 + hexDigitValue(text[pos]);
            ++pos;
        }
        if (pos == start + 2)
            escape.problem = "'\\x' is not followed by a hexadecimal digit";
    }
    escape.length = pos - start;
    if (escape.problem.empty() && escape.value > 0xFF)
        escape.problem = "the escape sequence '" + text.substr(start, escape.length) +
                         "' is out of range for a char (at most 255)";
    return escape;
}

// Java reads \ddd as octal, at most three digits: always writing three keeps a digit that
// follows the escape out of it.
std::string octalEscape(int value)
{
    std::string text = "\\";
    for (int shift = 6; shift >= 0; shift -= 3)
        text += static_cast<char>('0' + ((value >> shift) & 7));
    return text;
}

bool isSameInJava(char letter)
{
    const std::string javaEscapes = "ntrbf\\'\"";
    return javaEscapes.find(letter) != std::string::npos;
}

}  // namespace

EscapeSequence readEscape(const std::string& text, std::size_t start)
{
    EscapeSequence escape;
    if (start + 1 >= text.size()) {
        escape.length = 1;
        escape.problem = "a backslash ends the literal";
        return escape;
    }
    const char letter = text[start + 1];
    if (isOctalDigit(letter) || letter == 'x')
        return readNumericEscape(text, start);

    escape.length = 2;
    escape.value = simpleEscapeValue(letter);
    if (escape.value < 0)
        escape.problem = "unknown escape sequence '\\" + std::string(1, letter) + "'";
    return escape;
}

std::string firstEscapeProblem(const std::string& literal)
{
    for (std::size_t i = 0; i < literal.size(); ++i) {
        if (literal[i] != '\\')
            continue;
        const EscapeSequence escape = readEscape(literal, i);
        if (!escape.problem.empty())
            return escape.problem;
        i += escape.length - 1;
    }
    return "";
}

std::string toJavaEscapes(const std::string& literal)
{
    std::string java;
    for (std::size_t i = 0; i < literal.size(); ++i) {
        if (literal[i] != '\\') {
            java += literal[i];
            continue;
        }
        const EscapeSequence escape = readEscape(literal, i);
        const std::string original = literal.substr(i, escape.length);
        const bool printable = escape.value >= 32 && escape.value < 127;
        const char asChar = static_cast<char>(escape.value);
        if (escape.length == 2 && isSameInJava(literal[i + 1]))
            java += original;                 // \n, \t, \", ... mean the same in Java
        else if (printable && asChar != '\\' && asChar != '\'' && asChar != '"')
            java += asChar;                   // \? or \x41: just write the character
        else
            java += octalEscape(escape.value);   // \a, \v, \0, \x7F: by its code
        i += escape.length - 1;
    }
    return java;
}
