// ParseTree.h
// The derivation (parse) tree: interior nodes are grammar non-terminals, leaves are the tokens
// actually read (or ε). It follows the grammar exactly, so it is what we show for brief 4.3.
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

struct ParseTreeNode {
    std::string label;          // non-terminal name ("Stmt") or token lexeme ("while") or "ε"
    bool isTerminal = false;
    int line = 0;               // terminals only
    std::string terminal;       // terminals only: the grammar's name for the token read,
                                // e.g. "IDENTIFIER" for the leaf "count", ";" for ";"
    int production = -1;        // non-terminals only: index of the production applied here
                                // in Grammar::productions() (-1 until the parse succeeded)
    int depth = 0;              // 0 for the root, parent's depth + 1 for a child
    std::vector<std::unique_ptr<ParseTreeNode>> children;

    ParseTreeNode* addChild(const std::string& childLabel, bool childIsTerminal, int childLine = 0)
    {
        auto child = std::make_unique<ParseTreeNode>();
        child->label = childLabel;
        child->isTerminal = childIsTerminal;
        child->line = childLine;
        child->depth = depth + 1;
        children.push_back(std::move(child));
        return children.back().get();
    }
};
