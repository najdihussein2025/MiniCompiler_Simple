// SceneModel.h
// One automaton of the 3D scene, as data QML binds to: a list model of states and one of arrows
// (filled from SceneLayout), the start arrow, the bounds, and the per-state / per-arrow effects
// the animations set (colour tone, flash, pop-in, Moore group, offset, draw-in, glow).
// Showing a new automaton with the same states (the next step of the same algorithm) updates
// the rows in place, so QML can glide states to their new places instead of rebuilding.
// QML only draws and animates what is here; it never computes anything about the automaton.
#pragma once

#include "SceneLayout.h"

#include <QAbstractListModel>
#include <QObject>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <map>
#include <tuple>
#include <vector>

// Colour language of the explainer (shared with QML, see StateNode.qml / EdgeTube.qml).
namespace Tone {
enum Value {
    Idle = 0,     // dim white-blue
    Active = 1,   // cyan: the current set, an ε-closure
    Symbol = 2,   // amber: the symbol being read
    Accept = 3,   // green
    Reject = 4    // red: dead, stuck, rejected
};
}

struct NodeEffects {
    int tone = Tone::Idle;
    int toneDelay = 0;          // ms before the colour starts to change
    int toneSerial = 0;         // incremented on every change, so QML restarts its animation
    int flashTone = Tone::Idle; // a short burst of light
    int flashDelay = 0;
    int flashSerial = 0;
    int appearDelay = 0;        // pop-in: flies in from depth, scale + glow
    int appearSerial = 0;
    int group = -1;             // Moore: index of the state's group, -1 = none
    QVector3D offset;           // pushed away from its place (Moore groups, merges)
    QVector3D snapFrom;         // Thompson: starts this far away and glides home with its box
    int snapDuration = 0;
    int snapSerial = 0;
};

struct EdgeEffects {
    int tone = Tone::Idle;
    int toneDelay = 0;
    bool spread = false;        // the colour travels along the arrow instead of fading in
    int toneSerial = 0;
    int drawDelay = 0;          // draw-in along the tube
    int drawSerial = 0;
};

class SceneNodeModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { StateIdRole = Qt::UserRole + 1, LabelRole, NoteRole, LongLabelRole, CenterRole,
                AcceptingRole, StartRole, ToneRole, ToneDelayRole, ToneSerialRole, FlashToneRole,
                FlashDelayRole, FlashSerialRole, AppearDelayRole, AppearSerialRole, GroupRole,
                OffsetRole, SnapFromRole, SnapDurationRole, SnapSerialRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    friend class SceneModel;
    void changed(int row, const QList<int>& roles);

    std::vector<SceneNode> nodes;      // row = state id
    std::vector<NodeEffects> effects;
};

class SceneEdgeModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { FromRole = Qt::UserRole + 1, ToRole, LabelRole, EpsilonRole, SelfLoopRole,
                P0Role, P1Role, P2Role, P3Role, LabelPositionRole, ToneRole, ToneDelayRole,
                SpreadRole, ToneSerialRole, DrawDelayRole, DrawSerialRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    friend class SceneModel;
    void changed(int row, const QList<int>& roles);

    std::vector<SceneEdge> edges;
    std::vector<EdgeEffects> effects;
};

class SceneModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++ by the explainer")
    Q_PROPERTY(SceneNodeModel* nodes READ nodes CONSTANT)
    Q_PROPERTY(SceneEdgeModel* edges READ edges CONSTANT)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D origin READ origin NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D startFrom READ startFrom NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D startTo READ startTo NOTIFY layoutChanged)
    Q_PROPERTY(bool dimmed READ isDimmed NOTIFY layoutChanged)
    Q_PROPERTY(bool animate READ animate NOTIFY animateChanged)
    Q_PROPERTY(float stateRadius READ stateRadius CONSTANT)
    Q_PROPERTY(float ringRadius READ ringRadius CONSTANT)
public:
    explicit SceneModel(QObject* parent = nullptr);

    // Shows `automaton`. Same states as before (same labels for the ids both have): rows are
    // updated in place and new ones appended; otherwise everything is replaced.
    void showAutomaton(const Automaton& automaton);
    void clear();
    const SceneLayout& currentLayout() const { return layout; }

    // Where the layer sits in the scene (the input NFA is drawn above the DFA being built),
    // and whether it is drawn dimmer (a background layer).
    void setOrigin(const QVector3D& origin);
    void setDimmed(bool dimmed);
    // false: effects apply at once (scrubbing). true: QML animates them.
    void setAnimate(bool on);

    // Effects. Delays are in milliseconds, already divided by the playback speed.
    void clearEffects();
    void setTone(int stateId, int tone, int delayMs = 0);
    void flash(int stateId, int tone, int delayMs = 0);
    void appear(int stateId, int delayMs = 0);
    void setGroup(int stateId, int group);
    void setOffset(int stateId, const QVector3D& offset);
    void snap(int stateId, const QVector3D& from, int durationMs);
    // The arrow that draws `transition` (ε and symbol arrows between two states are apart).
    void setEdgeTone(const Transition& transition, int tone, int delayMs = 0, bool spread = false);
    void drawEdge(const Transition& transition, int delayMs = 0);

    // Scene coordinates (origin included), for particles and the test-word token.
    QVector3D nodePosition(int stateId) const;
    bool edgeCurve(const Transition& transition, QVector3D& p0, QVector3D& p1, QVector3D& p2,
                   QVector3D& p3) const;
    QVector3D boundsMin() const { return layout.boundsMin + layerOrigin; }
    QVector3D boundsMax() const { return layout.boundsMax + layerOrigin; }

    SceneNodeModel* nodes() { return &nodeModel; }
    SceneEdgeModel* edges() { return &edgeModel; }
    bool isEmpty() const { return layout.nodes.empty(); }
    QVector3D origin() const { return layerOrigin; }
    QVector3D startFrom() const { return layout.startFrom; }
    QVector3D startTo() const { return layout.startTo; }
    bool isDimmed() const { return dimmed; }
    bool animate() const { return animating; }
    static float stateRadius() { return SceneLayout::STATE_RADIUS; }
    static float ringRadius() { return SceneLayout::RING_RADIUS; }

signals:
    void layoutChanged();
    void animateChanged();

private:
    using EdgeKey = std::tuple<int, int, bool>;   // from, to, ε
    int edgeRow(const Transition& transition) const;
    bool sameStates(const Automaton& automaton) const;
    void updateInPlace();
    void replaceAll();

    SceneLayout layout;
    std::vector<std::string> labels;   // of the automaton shown, to recognise the next step
    SceneNodeModel nodeModel;
    SceneEdgeModel edgeModel;
    QVector3D layerOrigin;
    bool dimmed = false;
    bool animating = false;
};
