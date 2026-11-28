// ParseTreeView.h
// Draws the parse (derivation) tree of brief 4.3 top-down: non-terminals as outlined boxes,
// terminals as filled boxes holding the token text, ε leaves in grey. The layout is a "tidy
// tree": no two boxes overlap and every parent is centred above its children.
#pragma once

#include "../core/parser/ParseTree.h"
#include "DiagramView.h"

#include <QString>
#include <vector>

// fitAll(), zoomIn(), zoomOut() and Ctrl + wheel zoom come from DiagramView.
class ParseTreeView : public DiagramView {
    Q_OBJECT
public:
    explicit ParseTreeView(QWidget* parent = nullptr);

    void showTree(const ParseTreeNode& root);
    void clear();

private:
    // The tree copied into a flat vector (index 0 = root): simpler to lay out than pointers.
    struct Box {
        const ParseTreeNode* node = nullptr;
        QString text;               // what is printed in the box (long lexemes are shortened)
        qreal width = 0;
        int depth = 0;
        std::vector<int> children;  // indexes into `boxes`
        qreal offset = 0;           // x of this box relative to its parent
        qreal x = 0;                // final x of the box centre
    };

    // Outline of a laid-out subtree: for every depth below its root, the x of the leftmost
    // and of the rightmost box edge, relative to the root's centre.
    struct Contour {
        std::vector<qreal> left;
        std::vector<qreal> right;
    };

    int addBox(const ParseTreeNode& node, int depth);
    Contour layoutSubtree(int index);
    void placeBoxes(int index, qreal x);
    void drawEdges();
    void drawBox(const Box& box);
    QPointF startingPoint() const override;

    std::vector<Box> boxes;
};
