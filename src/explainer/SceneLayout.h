// SceneLayout.h
// Where every state and arrow of an automaton goes in the 3D explainer. The states keep the
// layered left-to-right placement of the 2D drawing (AutomatonLayout: column = breadth-first
// distance from the start state), each column pushed a little forward or back in depth.
// Arrows are cubic Bézier curves. Pure computation with no randomness, so the same automaton
// always gives the same picture.
#pragma once

#include "../core/automata/Automaton.h"

#include <QString>
#include <QVector3D>
#include <vector>

struct SceneNode {
    int stateId = 0;
    QString label;        // "q3", "D2": written on the sphere
    QString note;         // the NFA set of a DFA state ("{q0,q1}"), written under it; or ""
    bool longLabel = false;   // label too long for the sphere ("{D0,D2}"): written under it
    QVector3D center;
    bool accepting = false;
    bool start = false;
};

// One drawn arrow. Every transition between the same two states is merged into one arrow
// labelled "a, b", except that ε-moves and symbol moves stay apart (they are drawn differently).
struct SceneEdge {
    int from = 0;
    int to = 0;
    QString label;
    bool epsilon = false;
    bool selfLoop = false;
    QVector3D p0, p1, p2, p3;   // the curve: p0 on the source sphere, p3 on the target sphere
    QVector3D labelPosition;
};

struct SceneLayout {
    std::vector<SceneNode> nodes;   // indexed by state id
    std::vector<SceneEdge> edges;
    // The start arrow comes from far left (outside the picture) to the start state.
    QVector3D startFrom;
    QVector3D startTo;
    // Box around the states, their labels and loops (not the start arrow's tail).
    QVector3D boundsMin;
    QVector3D boundsMax;

    static SceneLayout compute(const Automaton& automaton);

    static constexpr float STATE_RADIUS = 24.0f;
    static constexpr int MAX_SPHERE_LABEL = 4;   // longer labels go under the sphere
    // Accepting states have a ring around them; arrows stop at the ring.
    static constexpr float RING_RADIUS = STATE_RADIUS * 1.38f;
};

// Point of the cubic Bézier curve p0..p3 at t in [0, 1].
QVector3D bezierPoint(const QVector3D& p0, const QVector3D& p1, const QVector3D& p2,
                      const QVector3D& p3, float t);
