// RegexToNfa.h
// Thompson's construction: turns a regular expression into an equivalent ε-NFA.
// Supported: literals, | (union), * (star), + (one or more), ? (optional), ( ), \e (empty string).
#pragma once

#include "AlgorithmStep.h"

#include <cstddef>
#include <string>

class RegexToNfa {
public:
    // Builds the NFA and records one step per sub-expression.
    static AlgorithmResult build(const std::string& regex);

    // Inserts the explicit concatenation operator '.' and converts to postfix
    // (shunting-yard). Exposed because it is useful to show and to test.
    static std::string toPostfix(const std::string& regex, std::string* error = nullptr);

    // The regex with its hidden concatenations written as '.', e.g. "a(b|c)*d" → "a.(b|c)*.d".
    static std::string withConcatenation(const std::string& regex, std::string* error = nullptr);

    // Every recorded step holds a copy of the NFA built so far, so the memory grows with the
    // square of the regex length. The page is for expressions a person types: 200 characters.
    static constexpr std::size_t MAX_LENGTH = 200;
};
