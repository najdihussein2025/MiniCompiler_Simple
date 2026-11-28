// AutomatonLayout.h
// Decides where every state of an automaton is drawn, using a simplified layered
// ("Sugiyama") graph drawing: states go into columns from left to right according to their
// distance from the start state, then each column is ordered and spread vertically so that
// connected states sit close together and edges cross as little as possible.
#pragma once

#include <QPointF>
#include <QSizeF>
#include <set>
#include <utility>
#include <vector>

// One arrow of the drawing. Parallel transitions are already merged into one edge.
struct LayoutEdge {
    int from = 0;
    int to = 0;
    qreal labelWidth = 0;   // width of the edge label, so columns leave room for it
};

// What the layout needs to know about one state.
struct LayoutState {
    QSizeF size;            // the drawn circle or rounded box
    qreal roomAbove = 0;    // extra free space wanted above it (for a self-loop)
};

class AutomatonLayout {
public:
    AutomatonLayout(std::vector<LayoutState> states, std::vector<LayoutEdge> edges, int startState);

    // Returns the centre of every state, indexed by state id.
    std::vector<QPointF> computeCentres();

    // True for an edge that closes a cycle (found by the depth-first search).
    bool isBackEdge(int from, int to) const { return backEdges.count({from, to}) > 0; }

private:
    using Column = std::vector<int>;   // state ids, top to bottom

    void depthFirstSearch(int state, int component, std::vector<int>& postOrder);
    void buildComponents();
    void assignBreadthFirstLayers(int root);
    std::vector<qreal> columnPositions() const;
    void arrangeComponent(const std::vector<int>& members);
    void repositionColumn(Column& column, bool lookLeft);
    qreal averageNeighbourY(int state, bool lookLeft) const;
    qreal separation(int upper, int lower) const;

    std::vector<LayoutState> states;
    std::vector<LayoutEdge> edges;
    int startState = 0;

    std::vector<std::vector<int>> successors;   // without self-loops
    std::vector<std::vector<int>> neighbours;   // successors + predecessors
    std::set<std::pair<int, int>> backEdges;

    std::vector<int> componentOf;   // -1 = not visited yet
    std::vector<bool> onStack;      // state is on the current DFS path
    std::vector<std::vector<int>> components;   // members in discovery order
    std::vector<int> layerOf;
    std::vector<QPointF> centres;
};
