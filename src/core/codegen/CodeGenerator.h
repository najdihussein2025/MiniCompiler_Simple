// CodeGenerator.h
// The last stage of the pipeline: writing the validated, type-annotated AST as a program in the
// target language. There is one generator per target (C++, Java, Python, C#). They all read
// the same shared AST, so no generator knows which parser built it, except through the
// GenerationContext below.
#pragma once

#include "../Diagnostic.h"
#include "../Language.h"
#include "../parser/Ast.h"

#include <memory>
#include <string>
#include <vector>

struct GenerationContext {
    // The language the program was written in. The AST already spells out most of its
    // meaning (types, which division, which conversion), but a few things depend on the source
    // language as a whole: how it prints numbers and booleans (C++ prints 10.0 as "10" and
    // true as "1", Java prints "10.0" and "true", C# "10" and "True", Python "10.0" and
    // "True"), and how it reads input (word by word or line by line).
    Language source = Language::Cpp;
};

class CodeGenerator {
public:
    virtual ~CodeGenerator() = default;

    virtual Language target() const = 0;

    // Writes the whole target program. A construct the target cannot express with the same
    // meaning is reported in `diagnostics` (stage Translation): an error when the program would
    // behave differently, a warning when only an edge case may differ.
    virtual std::string generate(const AstNode& program, const GenerationContext& context,
                                 std::vector<Diagnostic>& diagnostics) = 0;
};

// The generator for one target language.
std::unique_ptr<CodeGenerator> makeGenerator(Language target);
