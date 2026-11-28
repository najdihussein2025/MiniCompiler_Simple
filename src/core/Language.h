// Language.h
// The four language subsets the studio understands. Each one can be the SOURCE of a
// translation (it then has its own lexer DFA, grammar and parser) and the TARGET of one (it then
// has its own code generator).
#pragma once

#include <string>
#include <vector>

enum class Language { Cpp, Java, CSharp, Python };

// Every language, in the order the GUI lists them.
const std::vector<Language>& allLanguages();

// "C++", "Java", "C#", "Python": the name shown for a source language (the supported subset).
std::string languageName(Language language);

// "C++", "Java", "C#", "Python": the name of the real language (used for generated code).
std::string targetName(Language language);

// ".cpp", ".java", ".cs", ".py"
std::string fileExtension(Language language);

// Accepts the usual spellings: "cpp", "c++", "minic++", "java", "cs", "c#", "csharp", "py",
// "python", ... (case does not matter). Returns false for anything else.
bool languageFromName(const std::string& name, Language& language);

// The ID under which the compiler stores the hand-designed lexer DFA of each source language.
int lexerDfaIdFor(Language language);
