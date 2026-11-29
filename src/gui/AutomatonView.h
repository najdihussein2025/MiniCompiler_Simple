// AutomatonView.h
// Draws an Automaton as a state diagram: circles for states (double circle = accepting,
// small arrow = start), labelled arrows for transitions. Used by the Compiler and Automata Lab pages.
// Where the states go is decided by AutomatonLayout; this class only draws.
// It can also animate: new states pop in, highlighted states glow, minimisation groups get a
// colour each, and a dot travels along a transition to show a move of the automaton.
#pragma once

#include "../core/automata/Automaton.h"
#include "DiagramView.h"

#include <QPainterPath>
#include <QString>
#include <QStringList>
#include <map>
#include <set>
#include <vector>

class QAbstractGraphicsShapeItem;
class QGraphicsItem;
class QGraphicsSimpleTextItem;
class QVariantAnimation;

// fitAll(), zoomIn(), zoomOut() and Ctrl + wheel zoom come from DiagramView.
class AutomatonView : public DiagramView {
    Q_OBJECT
public:
    explicit AutomatonView(QWidget* parent = nullptr);

    // Redraws and fits to the view. The states in `appearing` pop in, and the arrows that
    // touch them fade in after them.
    void showAutomaton(const Automaton& automaton, const std::set<int>& appearing = {});
    // Paints these states in the accent colour with a glowing halo; empty set clears it.
    void highlightStates(const std::set<int>& stateIds);
    // Fills every state with the colour of its group (index = state id); empty = no colours.
    void setGroups(const std::vector<int>& groupOf);
    // A dot travels along the arrow of each move (from, to) in `durationMs` milliseconds.
    void animateMoves(const std::vector<std::pair<int, int>>& moves, int durationMs);
    void clear();
    // Always show the whole automaton, centred and re-fitted on every resize, instead of
    // starting a big one at a readable zoom (the Automata Lab uses this).
    void setFitAlways(bool on);
    void showMessage(const QString& text);   // a grey sentence instead of a drawing
    static QColor groupColour(int group);    // the fill used by setGroups for this group

public slots:
    // Zoom by 1.25x around the centre of the view; the view stops re-fitting itself until
    // fitToView() or the next showAutomaton().
    void zoomIn();
    void zoomOut();
    // Fits the whole drawing into the view, centred, and keeps it fitted on resize.
    void fitToView();

protected:
    QPointF startingPoint() const override;

private:
    // Every transition between the same two states becomes one arrow labelled "a, b".
    struct Edge {
        int from = 0;
        int to = 0;
        QString label;
    };

    // The items of one drawn state, kept so highlightStates() can recolour them.
    struct StateShape {
        QAbstractGraphicsShapeItem* body = nullptr;
        QAbstractGraphicsShapeItem* innerRing = nullptr;   // accepting states only
        std::vector<QGraphicsSimpleTextItem*> labelLines;
        int mainLineCount = 1;          // the first lines are the label, the rest the note
        QColor groupColour;             // fill when not highlighted (minimisation groups)
    };

    std::vector<Edge> mergeParallelTransitions() const;
    void countDegrees(const std::vector<Edge>& edges);
    void placeStates(const std::vector<Edge>& edges);
    QStringList labelLines(const State& state) const;
    static QStringList splitAtCommas(const QString& label);
    QSizeF stateSize(const State& state) const;
    QRectF stateRect(int stateId) const;
    qreal cornerRadius(int stateId) const;
    QPointF boundaryPoint(int stateId, const QPointF& towards) const;

    void drawState(const State& state);
    QString stateToolTip(const State& state) const;
    void drawStartArrow();
    void drawEdge(const Edge& edge, bool hasReverse);
    void drawSelfLoop(const Edge& edge);
    bool selfLoopGoesBelow(int stateId) const;
    void drawArrowHead(const QPointF& tip, const QPointF& comingFrom);
    void drawEdgeLabel(const Edge& edge, const QPainterPath& curve);
    void drawLabelAt(const QString& text, const QRectF& area);

    QPointF controlPoint(int from, int to, qreal bend) const;
    QPainterPath curveBetween(int from, int to, qreal bend) const;
    int statesCrossed(const QPainterPath& curve, int from, int to) const;
    bool canBeStraight(const Edge& edge, bool hasReverse) const;
    int edgesTooClose(const QPainterPath& curve) const;
    void rememberEdge(const QPainterPath& curve, qreal firstPart, qreal lastPart);
    QSizeF labelSize(const QString& text) const;
    qreal labelOverlap(const QRectF& area) const;
    void paintState(StateShape& shape, bool highlighted);
    void stopAnimations();
    void startAppearance(const std::vector<std::pair<QGraphicsItem*, QPointF>>& popping,
                         const std::vector<QGraphicsItem*>& fading);
    void removeHalos();
    void showEmptyState();   // "Type a regex and press Build" with an arrow above it
    void zoomAroundCentre(bool in);

    Automaton automaton;
    std::vector<QPointF> centres;            // indexed by state id
    std::vector<QSizeF> sizes;               // indexed by state id
    std::map<int, StateShape> shapes;        // state id -> its items
    std::vector<int> outDegree;              // arrows leaving / entering each state
    std::vector<int> inDegree;               // (self-loops not counted)
    std::vector<QRectF> usedLabelAreas;      // so two edge labels never sit on each other
    std::vector<std::vector<QPointF>> drawnEdgePoints;   // so bent edges do not run on top of each other
    int focusState = -1;                     // first highlighted state: a zoomed-in view shows it
    std::set<int> highlighted;                // states painted in the accent colour

    // Animation state. The items belong to the scene; the animations to this view.
    std::map<std::pair<int, int>, QPainterPath> edgeCurves;   // drawn arrow of each (from, to)
    std::vector<QGraphicsItem*> halos;        // glow behind the highlighted states
    std::vector<QGraphicsItem*> tokens;       // the moving dots
    QVariantAnimation* pulse = nullptr;       // makes the halos breathe (loops forever)
    QVariantAnimation* appearance = nullptr;  // pop-in of new states
    QVariantAnimation* travel = nullptr;      // dots moving along arrows
};
