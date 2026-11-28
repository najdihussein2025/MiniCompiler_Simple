// CodeGenerator.cpp
// Returns the code generator of the chosen target language.
#include "CodeGenerator.h"

#include "CSharpGenerator.h"
#include "CppGenerator.h"
#include "JavaGenerator.h"
#include "PythonGenerator.h"

std::unique_ptr<CodeGenerator> makeGenerator(Language target)
{
    switch (target) {
    case Language::Cpp:    return std::make_unique<CppGenerator>();
    case Language::Java:   return std::make_unique<JavaGenerator>();
    case Language::CSharp: return std::make_unique<CSharpGenerator>();
    case Language::Python: return std::make_unique<PythonGenerator>();
    }
    return std::make_unique<JavaGenerator>();
}
