// Literals.h
// What a literal means, as opposed to how it is written. "\x41", "\101" and "A" are the same
// string in C++; 010 is eight in C++ and Java but ten in C#, and a syntax error in Python;
// 'abc' is a string in Python and an error in C++. Semantic analysis decodes every literal
// with the rules of its source language and stores the value in AstNode::text, so the code
// generators only ever see values and write them back in their own syntax.
#pragma once

#include "../Language.h"

#include <string>

struct DecodedLiteral {
    std::string value;     // strings and chars: the bytes (UTF-8); ints: decimal digits
    std::string problem;   // "" when the literal is valid in its language
    std::string warning;   // something valid but worth saying (e.g. Python's unknown escapes)
};

// `lexeme` is the literal as written, quotes included.
DecodedLiteral decodeStringLiteral(Language language, const std::string& lexeme);
DecodedLiteral decodeCharLiteral(Language language, const std::string& lexeme);

// Integer literal: value = decimal digits of the number. problem when it is out of the int
// range (more than 2147483647) or not a valid number in this language (08 in C++/Java).
DecodedLiteral decodeIntLiteral(Language language, const std::string& lexeme);

// Floating literal: value = the digits without a type suffix ("2.5f" -> "2.5").
DecodedLiteral decodeFloatLiteral(const std::string& lexeme);

// Encodes a code point as UTF-8 (used by \u escapes).
std::string utf8(unsigned codePoint);
