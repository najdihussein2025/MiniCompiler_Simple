// Literals.cpp
// Reads the value of number, character and string literals, and checks their range.
#include "Literals.h"

#include "../lexer/Escapes.h"

namespace {

const long long kLargestInt = 2147483647;

int hexValue(char c)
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

// Reads exactly `count` hex digits at text[pos] (Java/C#/Python \u and \x forms).
bool readHex(const std::string& text, std::size_t pos, std::size_t count, unsigned& value)
{
    value = 0;
    if (pos + count > text.size())
        return false;
    for (std::size_t i = 0; i < count; ++i) {
        const int digit = hexValue(text[pos + i]);
        if (digit < 0)
            return false;
        value = value * 16 + static_cast<unsigned>(digit);
    }
    return true;
}

// One escape sequence starting at the backslash body[start]. Appends its value to `out`,
// returns how many characters it used, and sets `problem`/`warning` when needed.
std::size_t decodeEscape(Language language, const std::string& body, std::size_t start,
                         std::string& out, std::string& problem, std::string& warning)
{
    if (language == Language::Cpp) {
        const EscapeSequence escape = readEscape(body, start);
        if (!escape.problem.empty() && problem.empty())
            problem = escape.problem;
        out += static_cast<char>(escape.value);
        return escape.length;
    }
    if (start + 1 >= body.size()) {
        if (problem.empty())
            problem = "a backslash ends the literal";
        return 1;
    }

    const char letter = body[start + 1];
    // Escapes every language of the family writes the same way.
    switch (letter) {
    case 'n':  out += '\n'; return 2;
    case 't':  out += '\t'; return 2;
    case 'r':  out += '\r'; return 2;
    case 'b':  out += '\b'; return 2;
    case 'f':  out += '\f'; return 2;
    case '\\': out += '\\'; return 2;
    case '\'': out += '\''; return 2;
    case '"':  out += '"';  return 2;
    default:   break;
    }
    if ((letter == 'a' || letter == 'v') && language != Language::Java) {
        out += letter == 'a' ? '\a' : '\v';
        return 2;
    }
    if (letter == 'u') {
        unsigned codePoint = 0;
        if (!readHex(body, start + 2, 4, codePoint)) {
            if (problem.empty())
                problem = "'\\u' must be followed by four hexadecimal digits";
            return 2;
        }
        out += utf8(codePoint);
        return 6;
    }
    // Octal: Java \0 to \377 (one to three digits), Python \ooo; C# only has \0.
    if (isOctalDigit(letter)) {
        if (language == Language::CSharp) {
            if (letter == '0') {
                out += '\0';
                return 2;
            }
            if (problem.empty())
                problem = "unknown escape sequence '\\" + std::string(1, letter) + "'";
            return 2;
        }
        std::size_t pos = start + 1;
        unsigned value = 0;
        const std::size_t maxDigits = language == Language::Java && letter > '3' ? 2 : 3;
        while (pos < body.size() && pos < start + 1 + maxDigits && isOctalDigit(body[pos]))
            value = value * 8 + static_cast<unsigned>(body[pos++] - '0');
        out += utf8(value);
        return pos - start;
    }
    if (letter == 'x' && language != Language::Java) {
        // Python: exactly two hex digits. C#: one to four.
        std::size_t pos = start + 2;
        unsigned value = 0;
        const std::size_t maxDigits = language == Language::Python ? 2 : 4;
        while (pos < body.size() && pos < start + 2 + maxDigits && hexValue(body[pos]) >= 0)
            value = value * 16 + static_cast<unsigned>(hexValue(body[pos++]));
        if (pos == start + 2 || (language == Language::Python && pos != start + 4)) {
            if (problem.empty())
                problem = "'\\x' must be followed by hexadecimal digits";
            return 2;
        }
        out += utf8(value);
        return pos - start;
    }
    if (language == Language::Python) {
        // Python keeps an unknown escape as it is (backslash included), with a warning.
        out += '\\';
        out += letter;
        if (warning.empty())
            warning = "'\\" + std::string(1, letter) + "' is not an escape sequence in Python: the "
                      "backslash is kept (write '\\\\' to make that clear)";
        return 2;
    }
    if (problem.empty())
        problem = "unknown escape sequence '\\" + std::string(1, letter) + "'";
    return 2;
}

DecodedLiteral decodeQuoted(Language language, const std::string& lexeme)
{
    DecodedLiteral result;
    if (lexeme.size() < 2)
        return result;
    const std::string body = lexeme.substr(1, lexeme.size() - 2);
    for (std::size_t i = 0; i < body.size();) {
        if (body[i] != '\\') {
            result.value += body[i++];
            continue;
        }
        i += decodeEscape(language, body, i, result.value, result.problem, result.warning);
    }
    return result;
}

} // namespace

std::string utf8(unsigned codePoint)
{
    std::string text;
    if (codePoint < 0x80) {
        text += static_cast<char>(codePoint);
    } else if (codePoint < 0x800) {
        text += static_cast<char>(0xC0 | (codePoint >> 6));
        text += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else if (codePoint < 0x10000) {
        text += static_cast<char>(0xE0 | (codePoint >> 12));
        text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        text += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        text += static_cast<char>(0xF0 | (codePoint >> 18));
        text += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        text += static_cast<char>(0x80 | (codePoint & 0x3F));
    }
    return text;
}

DecodedLiteral decodeStringLiteral(Language language, const std::string& lexeme)
{
    return decodeQuoted(language, lexeme);
}

DecodedLiteral decodeCharLiteral(Language language, const std::string& lexeme)
{
    DecodedLiteral result = decodeQuoted(language, lexeme);
    if (!result.problem.empty() || language == Language::Cpp)
        return result;
    // Java and C# chars are 16-bit, C++ chars are bytes and Python has none: the subsets
    // keep to ASCII so that a char means the same thing in every target.
    if (result.value.size() != 1 || static_cast<unsigned char>(result.value[0]) > 127)
        result.problem = "a char of " + languageName(language) +
                         " must be an ASCII character (code 0 to 127)";
    return result;
}

DecodedLiteral decodeIntLiteral(Language language, const std::string& lexeme)
{
    DecodedLiteral result;
    // In C++ and Java a leading 0 means octal (010 is eight). C# has no octal literals, so 010
    // is ten. Python 3 rejects 010 altogether (octal is written 0o10).
    const bool leadingZero = lexeme.size() > 1 && lexeme[0] == '0';
    if (leadingZero && language == Language::Python) {
        bool allZeros = lexeme.find_first_not_of('0') == std::string::npos;
        if (!allZeros) {
            result.problem = "leading zeros are not allowed in Python integers (write " +
                             lexeme.substr(lexeme.find_first_not_of('0')) + ")";
            return result;
        }
    }
    const int base = leadingZero && (language == Language::Cpp || language == Language::Java) ? 8 : 10;
    long long value = 0;
    for (char digit : lexeme) {
        if (base == 8 && (digit == '8' || digit == '9')) {
            result.problem = "Invalid digit '" + std::string(1, digit) + "' in the octal number " +
                             lexeme + " (a number that starts with 0 is octal: digits 0 to 7 only)";
            return result;
        }
        value = value * base + (digit - '0');
        if (value > kLargestInt) {
            result.problem = "Integer literal " + lexeme + " is too large for an int";
            return result;
        }
    }
    result.value = std::to_string(value);
    return result;
}

DecodedLiteral decodeFloatLiteral(const std::string& lexeme)
{
    DecodedLiteral result;
    result.value = lexeme;
    if (!result.value.empty() && (result.value.back() == 'f' || result.value.back() == 'F'))
        result.value.pop_back();
    return result;
}
