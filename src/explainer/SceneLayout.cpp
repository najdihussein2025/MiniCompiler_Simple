// SceneLayout.cpp
#include "SceneLayout.h"

#include "../gui/AutomatonLayout.h"

#include <QStringList>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace {

const float R = SceneLayout::STATE_RADIUS;
const float X_STRETCH = 1.25f;     // 3D columns sit a bit further apart than in 2D
const float DEPTH_STEP = 16.0f;    // alternate columns / rows go this far forward or back
const float CHAR_WIDTH = 8.5f;     // rough width of one label character, for spacing
const float NOTE_HEIGHT = 26.0f;   // room under a sphere for its note
const float START_TAIL = 900.0f;   // the start arrow begins this far left of the start state

// Bend of an arrow, as a fraction of its length, to the left of its direction.
const float BEND_PAIR = 0.20f;     // A→B when B→A exists too: both curve, on opposite sides
const float BEND_EXTRA = 0.22f;    // each further arrow between the same two states
const float BEND_BACK = 0.32f;     // arrows pointing back (right to left), e.g. Thompson's star
const float BEND_AVOID = 0.26f;    // a straight arrow that would pass through another state
const float BACK_DEPTH = -34.0f;   // back arrows also dip behind the picture

struct EdgeKey {
    int from;
    int to;
    bool epsilon;
    bool operator<(const EdgeKey& other) const
    {
        return std::tie(from, to, epsilon) < std::tie(other.from, other.to, other.epsilon);
    }
};

std::vector<SceneEdge> mergeTransitions(const Automaton& automaton)
{
    const int count = static_cast<int>(automaton.states.size());
    std::map<EdgeKey, size_t> indexOf;
    std::vector<SceneEdge> edges;
    std::vector<QStringList> symbols;
    for (const Transition& t : automaton.transitions) {
        if (t.from < 0 || t.from >= count || t.to < 0 || t.to >= count)
            continue;
        const bool epsilon = t.symbol == EPSILON;
        const EdgeKey key{t.from, t.to, epsilon};
        if (indexOf.count(key) == 0) {
            indexOf[key] = edges.size();
            SceneEdge edge;
            edge.from = t.from;
            edge.to = t.to;
            edge.epsilon = epsilon;
            edge.selfLoop = t.from == t.to;
            edges.push_back(edge);
            symbols.emplace_back();
        }
        QStringList& list = symbols[indexOf[key]];
        const QString symbol = QString::fromStdString(t.symbol);
        if (!list.contains(symbol))
            list.append(symbol);
    }
    for (size_t i = 0; i < edges.size(); ++i)
        edges[i].label = symbols[i].join(", ");
    return edges;
}

// Column number of each state, recovered from the x of the 2D layout (one x per column).
std::vector<int> columnsFromX(const std::vector<QPointF>& centres)
{
    std::vector<qreal> xs;
    for (const QPointF& c : centres)
        xs.push_back(c.x());
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end(), [](qreal a, qreal b) { return std::abs(a - b) < 0.5; }),
             xs.end());
    std::vector<int> column;
    for (const QPointF& c : centres) {
        const auto it = std::lower_bound(xs.begin(), xs.end(), c.x() - 0.5);
        column.push_back(static_cast<int>(it - xs.begin()));
    }
    return column;
}

float distanceToSegment(const QVector3D& p, const QVector3D& a, const QVector3D& b)
{
    const QVector3D ab = b - a;
    const float lengthSquared = ab.lengthSquared();
    if (lengthSquared <= 0)
        return (p - a).length();
    const float t = std::clamp(QVector3D::dotProduct(p - a, ab) / lengthSquared, 0.0f, 1.0f);
    return (p - (a + ab * t)).length();
}

float stopRadius(const SceneNode& node)
{
    return node.accepting ? SceneLayout::RING_RADIUS : R;
}

void growBounds(SceneLayout& layout, const QVector3D& p, float margin)
{
    const QVector3D m(margin, margin, margin);
    layout.boundsMin = QVector3D(std::min(layout.boundsMin.x(), p.x() - m.x()),
                                 std::min(layout.boundsMin.y(), p.y() - m.y()),
                                 std::min(layout.boundsMin.z(), p.z() - m.z()));
    layout.boundsMax = QVector3D(std::max(layout.boundsMax.x(), p.x() + m.x()),
                                 std::max(layout.boundsMax.y(), p.y() + m.y()),
                                 std::max(layout.boundsMax.z(), p.z() + m.z()));
}

// Direction of a self-loop (radians, π/2 = above): above the state when that side is free,
// otherwise the middle of the widest free angle between the arrows touching the state, so the
// loop never sits on another arrow. The note under a DFA state and the start arrow coming
// from the left count as occupied directions. The other arrows must already be shaped.
float loopDirection(const SceneLayout& layout, int stateId)
{
    const float pi = float(M_PI);
    const SceneNode& node = layout.nodes[stateId];
    std::vector<float> taken;
    if (!node.note.isEmpty() || node.longLabel) {
        for (float a : {-0.33f * pi, -0.5f * pi, -0.67f * pi})   // the note is wide
            taken.push_back(a);
    }
    if (node.start)
        taken.push_back(pi);
    for (const SceneEdge& edge : layout.edges) {
        if (edge.selfLoop)
            continue;
        QVector3D d;
        if (edge.from == stateId)
            d = edge.p0 - node.center;
        else if (edge.to == stateId)
            d = edge.p3 - node.center;
        else
            continue;
        taken.push_back(std::atan2(d.y(), d.x()));
    }
    if (taken.empty())
        return pi / 2;

    std::sort(taken.begin(), taken.end());
    float widest = -1;
    float best = pi / 2;
    bool upIsFree = false;
    for (size_t i = 0; i < taken.size(); ++i) {
        const float from = taken[i];
        const float to = i + 1 < taken.size() ? taken[i + 1] : taken[0] + 2 * pi;
        const float gap = to - from;
        // Is "up" inside this gap, with room for the loop (≈ 50° each side)?
        const float up = std::remainder(pi / 2 - from, 2 * pi);
        const float upOffset = up < 0 ? up + 2 * pi : up;
        if (upOffset > 0.9f && gap - upOffset > 0.9f)
            upIsFree = true;
        if (gap > widest) {
            widest = gap;
            best = from + gap / 2;
        }
    }
    return upIsFree ? pi / 2 : best;
}

void shapeSelfLoop(SceneEdge& edge, const SceneNode& node, float direction)
{
    // Drawn pointing up (leaves at 120°, arcs over the state, comes back at 60°), then
    // turned towards `direction`.
    const float turn = direction - float(M_PI) / 2;
    const float cosTurn = std::cos(turn);
    const float sinTurn = std::sin(turn);
    const auto place = [&](float x, float y) {
        return node.center + QVector3D(x * cosTurn - y * sinTurn, x * sinTurn + y * cosTurn, 0);
    };
    const float leave = 2.09f;   // 120°
    const float enter = 1.05f;   // 60°
    const float stop = stopRadius(node);
    edge.p0 = place(std::cos(leave) * R, std::sin(leave) * R);
    edge.p3 = place(std::cos(enter) * stop, std::sin(enter) * stop);
    edge.p1 = place(-1.25f * R, 3.4f * R);
    edge.p2 = place(1.25f * R, 3.4f * R);
    edge.labelPosition = place(0, 0.75f * 3.4f * R + 14) + QVector3D(0, 0, 2);
}

void shapeArrow(SceneEdge& edge, const SceneNode& source, const SceneNode& target, float bend,
                float depth)
{
    const QVector3D a = source.center;
    const QVector3D b = target.center;
    const QVector3D d = b - a;
    const float length = d.length();
    QVector3D left(-d.y(), d.x(), 0);
    left = left.lengthSquared() > 0 ? left.normalized() : QVector3D(0, 1, 0);

    // A quadratic curve through `control`, written as a cubic one.
    const QVector3D control = (a + b) / 2 + left * (bend * length) + QVector3D(0, 0, depth);
    QVector3D p1 = a + (control - a) * (2.0f / 3.0f);
    QVector3D p2 = b + (control - b) * (2.0f / 3.0f);
    edge.p0 = a + (p1 - a).normalized() * R;
    edge.p3 = b + (p2 - b).normalized() * stopRadius(target);
    edge.p1 = p1;
    edge.p2 = p2;
    const float side = bend >= 0 ? 1.0f : -1.0f;
    edge.labelPosition = bezierPoint(edge.p0, edge.p1, edge.p2, edge.p3, 0.5f) + left * (13.0f * side) +
                         QVector3D(0, 0, 3);
}

// Two arrow labels that would overlap (e.g. a loop's label above a long arc's label) are
// pushed apart vertically, the later one moving away from the earlier one.
void separateEdgeLabels(std::vector<SceneEdge>& edges)
{
    const float lineHeight = 18.0f;
    for (int round = 0; round < 3; ++round) {
        bool moved = false;
        for (size_t j = 0; j < edges.size(); ++j) {
            for (size_t i = 0; i < j; ++i) {
                const QVector3D d = edges[j].labelPosition - edges[i].labelPosition;
                const float halfWidths = (static_cast<float>(edges[i].label.size() + edges[j].label.size()) *
                                          CHAR_WIDTH + 32) / 2;
                if (std::abs(d.x()) < halfWidths && std::abs(d.y()) < lineHeight) {
                    const float away = d.y() >= 0 ? 1.0f : -1.0f;
                    edges[j].labelPosition.setY(edges[i].labelPosition.y() + away * lineHeight);
                    moved = true;
                }
            }
        }
        if (!moved)
            break;
    }
}

}   // namespace

QVector3D bezierPoint(const QVector3D& p0, const QVector3D& p1, const QVector3D& p2, const QVector3D& p3,
                      float t)
{
    const float u = 1 - t;
    return p0 * (u * u * u) + p1 * (3 * u * u * t) + p2 * (3 * u * t * t) + p3 * (t * t * t);
}

SceneLayout SceneLayout::compute(const Automaton& automaton)
{
    SceneLayout layout;
    const int count = static_cast<int>(automaton.states.size());
    if (count == 0)
        return layout;

    layout.edges = mergeTransitions(automaton);

    // 1. Ask the 2D layout where the states go (with room for notes, labels and loops).
    std::vector<LayoutState> layoutStates;
    for (const State& state : automaton.states) {
        const bool longLabel = QString::fromStdString(state.label).size() > MAX_SPHERE_LABEL;
        const float textWidth = static_cast<float>(std::max(state.note.size(), longLabel ? state.label.size() : 0));
        const float width = std::max(2 * R + 24, textWidth * CHAR_WIDTH);
        const float height = 2 * R + (state.note.empty() ? 0 : NOTE_HEIGHT) + (longLabel ? NOTE_HEIGHT : 0);
        layoutStates.push_back({QSizeF(width, height), 0});
    }
    std::vector<LayoutEdge> layoutEdges;
    for (const SceneEdge& edge : layout.edges) {
        layoutEdges.push_back({edge.from, edge.to, edge.label.size() * CHAR_WIDTH});
        if (edge.selfLoop)
            layoutStates[edge.from].roomAbove = 3.0f * R;
    }
    AutomatonLayout flat(layoutStates, layoutEdges, automaton.startState);
    const std::vector<QPointF> centres = flat.computeCentres();
    const std::vector<int> column = columnsFromX(centres);

    // 2. Into 3D: centred on the origin, y pointing up, alternate states a little in depth.
    qreal minX = centres[0].x(), maxX = minX, minY = centres[0].y(), maxY = minY;
    for (const QPointF& c : centres) {
        minX = std::min(minX, c.x());
        maxX = std::max(maxX, c.x());
        minY = std::min(minY, c.y());
        maxY = std::max(maxY, c.y());
    }
    const QPointF middle((minX + maxX) / 2, (minY + maxY) / 2);
    std::vector<int> rowInColumn(count, 0);
    for (int id = 0; id < count; ++id) {
        for (int other = 0; other < count; ++other) {
            if (column[other] == column[id] && centres[other].y() < centres[id].y())
                ++rowInColumn[id];
        }
    }

    layout.nodes.resize(count);
    for (int id = 0; id < count; ++id) {
        const State& state = automaton.states[id];
        SceneNode& node = layout.nodes[id];
        node.stateId = id;
        node.label = QString::fromStdString(state.label);
        node.note = QString::fromStdString(state.note);
        node.longLabel = node.label.size() > MAX_SPHERE_LABEL;
        node.accepting = state.isAccepting;
        node.start = id == automaton.startState;
        const float depth = ((column[id] + rowInColumn[id]) % 2 == 0 ? 1.0f : -1.0f) * DEPTH_STEP;
        node.center = QVector3D(static_cast<float>(centres[id].x() - middle.x()) * X_STRETCH,
                                static_cast<float>(middle.y() - centres[id].y()), depth);
    }

    // 3. The arrows. Arrows between the same two states get increasing bends so none overlap.
    std::map<std::pair<int, int>, int> sameDirectionSeen;
    std::map<std::pair<int, int>, int> directedCount;
    for (const SceneEdge& edge : layout.edges)
        ++directedCount[{edge.from, edge.to}];
    for (SceneEdge& edge : layout.edges) {
        const SceneNode& source = layout.nodes[edge.from];
        const SceneNode& target = layout.nodes[edge.to];
        if (edge.selfLoop)
            continue;   // after the other arrows, so it can avoid them
        const int index = sameDirectionSeen[{edge.from, edge.to}]++;
        const bool hasReverse = directedCount.count({edge.to, edge.from}) > 0;
        const bool pointsBack = column[edge.to] <= column[edge.from];

        float bend = (hasReverse ? BEND_PAIR : 0.0f) + BEND_EXTRA * static_cast<float>(index);
        float depth = 0;
        if (pointsBack) {
            bend = std::max(bend, BEND_BACK);
            depth = BACK_DEPTH;
        }
        if (bend == 0) {
            for (const SceneNode& other : layout.nodes) {
                if (other.stateId != edge.from && other.stateId != edge.to &&
                    distanceToSegment(other.center, source.center, target.center) < 1.6f * R) {
                    bend = BEND_AVOID;
                    break;
                }
            }
        }
        shapeArrow(edge, source, target, bend, depth);
    }
    for (SceneEdge& edge : layout.edges) {
        if (edge.selfLoop)
            shapeSelfLoop(edge, layout.nodes[edge.from], loopDirection(layout, edge.from));
    }

    separateEdgeLabels(layout.edges);

    // 4. Start arrow and bounds.
    const SceneNode& start = layout.nodes[std::clamp(automaton.startState, 0, count - 1)];
    layout.startTo = start.center - QVector3D(stopRadius(start), 0, 0);
    layout.startFrom = layout.startTo - QVector3D(START_TAIL, 0, 0);

    layout.boundsMin = layout.boundsMax = layout.nodes[0].center;
    for (const SceneNode& node : layout.nodes) {
        growBounds(layout, node.center, RING_RADIUS + 4);
        const int linesBelow = (node.note.isEmpty() ? 0 : 1) + (node.longLabel ? 1 : 0);
        if (linesBelow > 0) {
            const qsizetype longest = std::max(node.note.size(), node.longLabel ? node.label.size() : 0);
            const float half = static_cast<float>(longest) * CHAR_WIDTH / 2;
            const float depth = R + NOTE_HEIGHT * static_cast<float>(linesBelow);
            growBounds(layout, node.center + QVector3D(-half, -depth, 0), 4);
            growBounds(layout, node.center + QVector3D(half, -depth, 0), 4);
        }
    }
    for (const SceneEdge& edge : layout.edges) {
        growBounds(layout, edge.labelPosition, 14);
        growBounds(layout, bezierPoint(edge.p0, edge.p1, edge.p2, edge.p3, 0.5f), 6);
    }
    growBounds(layout, layout.startTo - QVector3D(60, 0, 0), 4);   // a piece of the start arrow
    return layout;
}
