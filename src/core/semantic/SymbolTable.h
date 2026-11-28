// SymbolTable.h
// Scoped symbol table: a stack of scopes, one per block. Lookup walks from the innermost
// scope outwards, which is how C++ and Java resolve names.
#pragma once

#include <map>
#include <string>
#include <vector>

struct Symbol {
    std::string name;
    std::string type;          // "int", "float", "double", "char", "bool", "string"
    int scopeDepth = 0;        // 0 = body of main, 1 = first nested block, ...
    int line = 0;              // declaration line
    int column = 0;            // column of the name in the declaration
    bool initialized = false;  // has a value been assigned (initializer, assignment or cin)?
    bool used = false;         // has the variable been read?
};

class SymbolTable {
public:
    void enterScope();
    void exitScope();
    int depth() const;         // current scope depth (0 after the first enterScope)

    // Declares in the current scope. Returns false if the name already exists in THIS scope.
    bool declare(const Symbol& symbol);

    // Innermost visible symbol with this name, or nullptr.
    Symbol* lookup(const std::string& name);

    // Every symbol ever declared, in declaration order (kept after scopes close, for the GUI).
    const std::vector<Symbol>& allSymbols() const { return history; }

private:
    // Each scope maps a name to the index of the symbol in `history`.
    std::vector<std::map<std::string, size_t>> scopes;
    std::vector<Symbol> history;
};
