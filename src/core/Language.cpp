// Language.cpp
// Names, file extensions and lexer IDs (1–4) of the four languages.
#include "Language.h"

#include <cctype>

const std::vector<Language>& allLanguages()
{
    static const std::vector<Language> languages = {Language::Cpp, Language::Java,
                                                    Language::CSharp, Language::Python};
    return languages;
}

std::string languageName(Language language)
{
    switch (language) {
    case Language::Cpp:    return "C++";
    case Language::Java:   return "Java";
    case Language::CSharp: return "C#";
    case Language::Python: return "Python";
    }
    return "?";
}

std::string targetName(Language language)
{
    switch (language) {
    case Language::Cpp:    return "C++";
    case Language::Java:   return "Java";
    case Language::CSharp: return "C#";
    case Language::Python: return "Python";
    }
    return "?";
}

std::string fileExtension(Language language)
{
    switch (language) {
    case Language::Cpp:    return ".cpp";
    case Language::Java:   return ".java";
    case Language::CSharp: return ".cs";
    case Language::Python: return ".py";
    }
    return "";
}

bool languageFromName(const std::string& name, Language& language)
{
    std::string key;
    for (char c : name)
        key += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (key.compare(0, 4, "mini") == 0)
        key = key.substr(4);

    if (key == "cpp" || key == "c++" || key == "cc") {
        language = Language::Cpp;
        return true;
    }
    if (key == "java") {
        language = Language::Java;
        return true;
    }
    if (key == "cs" || key == "c#" || key == "csharp") {
        language = Language::CSharp;
        return true;
    }
    if (key == "py" || key == "python") {
        language = Language::Python;
        return true;
    }
    return false;
}

int lexerDfaIdFor(Language language)
{
    switch (language) {
    case Language::Cpp:    return 1;
    case Language::Java:   return 2;
    case Language::CSharp: return 3;
    case Language::Python: return 4;
    }
    return 1;
}
