// SymbolTable.cpp
// A scope is a map from a name to the symbol's position in `history`. Keeping the symbols
// themselves in `history` means they survive when their scope closes, so the GUI can still
// list every variable after the analysis has finished.

#include "SymbolTable.h"

void SymbolTable::enterScope()
{
    scopes.emplace_back();
}

void SymbolTable::exitScope()
{
    if (!scopes.empty())
        scopes.pop_back();
}

int SymbolTable::depth() const
{
    return static_cast<int>(scopes.size()) - 1;
}

bool SymbolTable::declare(const Symbol& symbol)
{
    if (scopes.empty())
        enterScope();

    std::map<std::string, size_t>& currentScope = scopes.back();
    if (currentScope.count(symbol.name) > 0)
        return false;

    Symbol stored = symbol;
    stored.scopeDepth = depth();
    history.push_back(stored);
    currentScope[symbol.name] = history.size() - 1;
    return true;
}

Symbol* SymbolTable::lookup(const std::string& name)
{
    // Innermost scope first: a variable in an inner block hides one with the same name outside.
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope) {
        const auto found = scope->find(name);
        if (found != scope->end())
            return &history[found->second];
    }
    return nullptr;
}
