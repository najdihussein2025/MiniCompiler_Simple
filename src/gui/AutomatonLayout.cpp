// AutomatonLayout.cpp
#include "AutomatonLayout.h"

#include <algorithm>
#include <queue>

namespace {

const qreal MIN_COLUMN_GAP = 70;   // horizontal space between two columns of states
const qreal LABEL_ROOM = 48;       // free space around an edge label inside a column gap
const qreal ROW_GAP = 26;          // vertical space between two states of one column
const qreal COMPONENT_GAP = 60;    // between unconnected pieces of an automaton
const int SWEEPS = 4;              // left-right passes of the ordering heuristic

}   // namespace

AutomatonLayout::AutomatonLayout(std::vector<LayoutState> stateList, std::vector<LayoutEdge> edgeList,
                                 int start)
    : states(std::move(stateList)), edges(std::move(edgeList)), startState(start)
{
    const size_t count = states.size();
    successors.resize(count);
    neighbours.resize(count);
    for (const LayoutEdge& edge : edges) {
        if (edge.from == edge.to)
            continue;   // a self-loop never influences where a state goes
        successors[edge.from].push_back(edge.to);
        neighbours[edge.from].push_back(edge.to);
        neighbours[edge.to].push_back(edge.from);
    }
}

std::vector<QPointF> AutomatonLayout::computeCentres()
{
    centres.assign(states.size(), QPointF(0, 0));
    if (states.empty())
        return centres;

    buildComponents();

    const std::vector<qreal> columnX = columnPositions();
    for (size_t id = 0; id < states.size(); ++id)
        centres[id].setX(columnX[layerOf[id]]);

    // Each connected piece gets its own horizontal band, one below the other.
    qreal bandTop = 0;
    for (const std::vector<int>& members : components) {
        arrangeComponent(members);
        qreal top = 0;
        qreal bottom = 0;
        bool first = true;
        for (int id : members) {
            const qreal half = states[id].size.height() / 2;
            const qreal stateTop = centres[id].y() - half - states[id].roomAbove;
            top = first ? stateTop : std::min(top, stateTop);
            bottom = first ? centres[id].y() + half : std::max(bottom, centres[id].y() + half);
            first = false;
        }
        for (int id : members)
            centres[id].ry() += bandTop - top;
        bandTop += bottom - top + COMPONENT_GAP;
    }
    return centres;
}

// The start state's piece comes first. Other pieces (states the start cannot reach) start
// from a state nobody points to, which is where that piece begins.
void AutomatonLayout::buildComponents()
{
    const int count = static_cast<int>(states.size());
    componentOf.assign(count, -1);
    onStack.assign(count, false);
    layerOf.assign(count, 0);

    std::vector<int> incoming(count, 0);
    for (int from = 0; from < count; ++from) {
        for (int to : successors[from])
            ++incoming[to];
    }

    int root = (startState >= 0 && startState < count) ? startState : 0;
    while (root != -1) {
        components.emplace_back();
        std::vector<int> postOrder;
        depthFirstSearch(root, static_cast<int>(components.size()) - 1, postOrder);
        assignBreadthFirstLayers(root);

        root = -1;
        for (int id = 0; id < count && root == -1; ++id) {
            if (componentOf[id] == -1 && incoming[id] == 0)
                root = id;
        }
        for (int id = 0; id < count && root == -1; ++id) {
            if (componentOf[id] == -1)
                root = id;
        }
    }
}

// Classic DFS. An edge to a state that is still on the current path closes a cycle: it is a
// back edge. Removing the back edges leaves a graph without cycles (a DAG).
void AutomatonLayout::depthFirstSearch(int state, int component, std::vector<int>& postOrder)
{
    componentOf[state] = component;
    onStack[state] = true;
    components[component].push_back(state);
    for (int next : successors[state]) {
        if (componentOf[next] == -1)
            depthFirstSearch(next, component, postOrder);
        else if (onStack[next])
            backEdges.insert({state, next});
    }
    onStack[state] = false;
    postOrder.push_back(state);
}

// Column of a state = number of moves needed to reach it from the start (breadth-first
// search). This keeps the drawing compact. One fix-up: when an edge would join two states of
// the same column, its target moves one column right, so no arrow runs vertically inside a
// column (e.g. "=" -> "op" in the lexer DFA).

void AutomatonLayout::assignBreadthFirstLayers(int root)
{
    const int component = componentOf[root];
    std::vector<bool> seen(states.size(), false);
    std::queue<int> toVisit;
    toVisit.push(root);
    seen[root] = true;
    while (!toVisit.empty()) {
        const int state = toVisit.front();
        toVisit.pop();
        for (int next : successors[state]) {
            if (!seen[next] && componentOf[next] == component) {
                seen[next] = true;
                layerOf[next] = layerOf[state] + 1;
                toVisit.push(next);
            }
        }
    }

    // Fix-up. Back edges are skipped, so states only move along a graph without cycles and the
    // loop must stop; the round limit is just a safety net.
    const std::vector<int>& members = components[component];
    bool moved = true;
    for (size_t round = 0; moved && round < members.size(); ++round) {
        moved = false;
        for (int state : members) {
            for (int next : successors[state]) {
                if (layerOf[next] == layerOf[state] && !isBackEdge(state, next)) {
                    ++layerOf[next];
                    moved = true;
                }
            }
        }
    }
}

// x of every column: wide enough for its widest state, with a gap that fits the labels of the
// edges between this column and the next one.
std::vector<qreal> AutomatonLayout::columnPositions() const
{
    const int layerCount = *std::max_element(layerOf.begin(), layerOf.end()) + 1;
    std::vector<qreal> width(layerCount, 0);
    std::vector<qreal> gapAfter(layerCount, MIN_COLUMN_GAP);
    for (size_t id = 0; id < states.size(); ++id)
        width[layerOf[id]] = std::max(width[layerOf[id]], states[id].size.width());
    for (const LayoutEdge& edge : edges) {
        const int left = std::min(layerOf[edge.from], layerOf[edge.to]);
        const int right = std::max(layerOf[edge.from], layerOf[edge.to]);
        if (right == left + 1)
            gapAfter[left] = std::max(gapAfter[left], edge.labelWidth + LABEL_ROOM);
    }

    std::vector<qreal> x(layerCount, 0);
    for (int layer = 1; layer < layerCount; ++layer)
        x[layer] = x[layer - 1] + width[layer - 1] / 2 + gapAfter[layer - 1] + width[layer] / 2;
    return x;
}

// Barycenter heuristic: a state wants to be at the average height of its neighbours in the
// columns on one side. Sweeping left-to-right then right-to-left a few times pulls connected
// states next to each other, which removes most edge crossings.
void AutomatonLayout::arrangeComponent(const std::vector<int>& members)
{
    int lastLayer = 0;
    for (int id : members)
        lastLayer = std::max(lastLayer, layerOf[id]);
    std::vector<Column> columns(lastLayer + 1);
    for (int id : members)
        columns[layerOf[id]].push_back(id);   // DFS discovery order to begin with

    for (int round = 0; round < SWEEPS; ++round) {
        for (int layer = 0; layer <= lastLayer; ++layer)
            repositionColumn(columns[layer], true);
        for (int layer = lastLayer - 1; layer >= 0; --layer)
            repositionColumn(columns[layer], false);
    }
    // Finish with a left-to-right pass: the drawing is read in that direction.
    for (int layer = 0; layer <= lastLayer; ++layer)
        repositionColumn(columns[layer], true);
}

void AutomatonLayout::repositionColumn(Column& column, bool lookLeft)
{
    std::vector<std::pair<qreal, int>> wanted;   // (wished y, state)
    for (int id : column)
        wanted.push_back({averageNeighbourY(id, lookLeft), id});
    std::stable_sort(wanted.begin(), wanted.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });

    // Top to bottom: each state as close to its wish as possible without touching the one above.
    std::vector<qreal> y(wanted.size());
    qreal drift = 0;
    for (size_t i = 0; i < wanted.size(); ++i) {
        column[i] = wanted[i].second;
        y[i] = wanted[i].first;
        if (i > 0)
            y[i] = std::max(y[i], y[i - 1] + separation(column[i - 1], column[i]));
        drift += y[i] - wanted[i].first;
    }
    // The pass above only ever pushes states down; move the column back up so that, on
    // average, the states stay where they wanted to be.
    drift /= static_cast<qreal>(wanted.size());
    for (size_t i = 0; i < column.size(); ++i)
        centres[column[i]].setY(y[i] - drift);
}

qreal AutomatonLayout::averageNeighbourY(int state, bool lookLeft) const
{
    qreal sum = 0;
    int count = 0;
    for (int other : neighbours[state]) {
        const bool onWantedSide = lookLeft ? layerOf[other] < layerOf[state]
                                           : layerOf[other] > layerOf[state];
        if (onWantedSide && componentOf[other] == componentOf[state]) {
            sum += centres[other].y();
            ++count;
        }
    }
    return count > 0 ? sum / count : centres[state].y();
}

qreal AutomatonLayout::separation(int upper, int lower) const
{
    return states[upper].size.height() / 2 + ROW_GAP + states[lower].roomAbove +
           states[lower].size.height() / 2;
}
