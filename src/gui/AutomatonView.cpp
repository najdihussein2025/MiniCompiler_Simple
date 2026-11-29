// AutomatonView.cpp
#include "AutomatonView.h"

#include "AutomatonLayout.h"
#include "Theme.h"

#include <QEasingCurve>
#include <QFontMetricsF>
#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QLineF>
#include <QSet>
#include <QStringList>
#include <QVariantAnimation>
#include <QtMath>
#include <algorithm>

namespace {

const qreal STATE_HEIGHT = 44;         // also the diameter of the smallest circle
const qreal MAX_CIRCLE = 58;           // a label that needs more room gets a rounded box
const qreal BOX_RADIUS = 14;           // corners of states whose label needs several lines
const qreal RING_GAP = 4;              // between the two circles of an accepting state
const qreal STATE_LINE_WIDTH = 1.6;
const qreal EDGE_LINE_WIDTH = 1.3;
const qreal ARROW_LENGTH = 10;
const qreal ARROW_HALF_WIDTH = 4.5;
const qreal START_ARROW_LENGTH = 34;
const qreal LOOP_HEIGHT = 36;          // how far a self-loop rises above its state
const qreal BEND_STEP = 34;            // how much more an edge bends at each routing attempt
const qreal CLEARANCE = 6;             // minimum distance between an edge and a foreign state
const qreal EDGE_SPACING = 16;         // minimum distance between two bent edges

const qreal READABLE_SCALE = 0.6;      // fitted below this zoom, the labels are too small
const qreal START_SCALE = 0.85;        // the zoom used instead
const qreal Z_EDGE = 1;
const qreal Z_STATE = 2;
const qreal Z_LABEL = 3;
const qreal Z_HALO = 1.5;              // behind the states, above the arrows
const qreal Z_TOKEN = 5;               // the moving dot, above everything

const int APPEAR_MS = 650;
const int PULSE_MS = 1400;
const qreal HALO_GROWTH = 8;           // how far the glow reaches past the state's border

// Soft fills for the groups of the minimisation (one colour per group, repeating).
const QColor GROUP_COLOURS[] = {QColor("#FEF3C7"), QColor("#DCFCE7"), QColor("#FCE7F3"),
                                QColor("#E0E7FF"), QColor("#CFFAFE"), QColor("#FFE4E6"),
                                QColor("#ECFCCB"), QColor("#F3E8FF")};

// Items with no parent: a state's label and inner ring are children of its body.
QSet<QGraphicsItem*> topLevelItems(QGraphicsScene* scene)
{
    QSet<QGraphicsItem*> items;
    for (QGraphicsItem* item : scene->items()) {
        if (item->parentItem() == nullptr)
            items.insert(item);
    }
    return items;
}

QFont stateFont()
{
    return Theme::diagramFont(13, QFont::Medium);
}

QFont edgeLabelFont()
{
    return Theme::diagramCodeFont(12);
}

QPointF unitVector(const QPointF& v)
{
    const qreal length = qSqrt(QPointF::dotProduct(v, v));
    return length > 0 ? v / length : QPointF(1, 0);
}

QPen linePen(const QColor& colour, qreal width)
{
    QPen pen(colour, width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

// Points spread along the part of a curve between `firstPart` and `lastPart` (fractions of
// its length).
std::vector<QPointF> samplePoints(const QPainterPath& curve, qreal firstPart, qreal lastPart)
{
    const int count = 20;
    std::vector<QPointF> points;
    for (int i = 0; i < count; ++i)
        points.push_back(curve.pointAtPercent(firstPart + (lastPart - firstPart) * i / (count - 1)));
    return points;
}

// Centres a text item on a point.
void centreText(QGraphicsSimpleTextItem* text, const QPointF& centre)
{
    const QRectF box = text->boundingRect();
    text->setPos(centre.x() - box.width() / 2, centre.y() - box.height() / 2);
}

}   // namespace

AutomatonView::AutomatonView(QWidget* parent) : DiagramView(parent)
{
    // The lexer DFA (about 30 states) fitted into a tab has labels a few pixels high. A big
    // automaton therefore starts at a readable zoom next to its start state; the view follows
    // the highlighted states, and Fit shows the whole automaton.
    setReadableZoom(READABLE_SCALE, START_SCALE);
    // White canvas without a frame of its own: the page draws the card around it.
    setFrameShape(QFrame::NoFrame);
    setStyleSheet(QStringLiteral("AutomatonView { background: #FFFFFF; border: none; }"));
    diagramScene()->setBackgroundBrush(QColor("#FFFFFF"));
    showEmptyState();

    // The halos of the highlighted states grow and fade a little, again and again.
    pulse = new QVariantAnimation(this);
    pulse->setDuration(PULSE_MS);
    pulse->setStartValue(0.0);
    pulse->setKeyValueAt(0.5, 1.0);
    pulse->setEndValue(0.0);
    pulse->setLoopCount(-1);
    pulse->setEasingCurve(QEasingCurve::InOutSine);
    connect(pulse, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        const qreal v = value.toReal();
        for (QGraphicsItem* halo : halos) {
            halo->setOpacity(0.35 + 0.5 * v);
            halo->setScale(1.0 + 0.06 * v);
        }
    });
}

void AutomatonView::stopAnimations()
{
    pulse->stop();
    for (QVariantAnimation** animation : {&appearance, &travel}) {
        if (*animation) {
            (*animation)->stop();
            (*animation)->deleteLater();
            *animation = nullptr;
        }
    }
    // The scene is about to be cleared, which deletes the items themselves.
    halos.clear();
    tokens.clear();
}

// The highlighted state if there is one, otherwise the start state near the left edge, so the
// window shows what comes after it.
void AutomatonView::setFitAlways(bool on)
{
    setReadableZoom(on ? 0.0 : READABLE_SCALE, START_SCALE);   // applied by the next drawing
}

QPointF AutomatonView::startingPoint() const
{
    if (focusState >= 0 && focusState < int(centres.size()))
        return centres[focusState];
    const int start = automaton.startState;
    if (start < 0 || start >= int(centres.size()))
        return DiagramView::startingPoint();
    const qreal visibleWidth = mapToScene(viewport()->rect()).boundingRect().width();
    return centres[start] + QPointF(visibleWidth / 2 - START_ARROW_LENGTH - STATE_HEIGHT, 0);
}

void AutomatonView::clear()
{
    stopAnimations();
    edgeCurves.clear();
    highlighted.clear();
    automaton = Automaton();
    focusState = -1;
    shapes.clear();
    centres.clear();
    sizes.clear();
    showEmptyState();
}

void AutomatonView::showEmptyState()
{
    QGraphicsScene* scene = diagramScene();
    scene->clear();
    const QColor hint("#94A3B8");
    auto* arrow = scene->addSimpleText(QStringLiteral("↑"), Theme::diagramFont(22));
    arrow->setBrush(hint);
    auto* text = scene->addSimpleText(tr("Type a regex and press Build"), Theme::diagramFont(14));
    text->setBrush(hint);
    centreText(arrow, QPointF(0, -16));
    centreText(text, QPointF(0, 16));
    finishDrawing();
}

void AutomatonView::zoomAroundCentre(bool in)
{
    // Buttons sit outside the view, so zoom around its centre rather than under the mouse.
    const ViewportAnchor anchor = transformationAnchor();
    setTransformationAnchor(QGraphicsView::AnchorViewCenter);
    const qreal before = transform().m11();
    if (in)
        DiagramView::zoomIn();
    else
        DiagramView::zoomOut();
    // DiagramView steps by 1.2; top it up to 1.25 unless the zoom limit was hit.
    const qreal step = transform().m11() / before;
    const qreal wanted = in ? 1.25 : 1.0 / 1.25;
    if (qAbs(step - (in ? 1.2 : 1.0 / 1.2)) < 1e-6)
        scale(wanted / step, wanted / step);
    setTransformationAnchor(anchor);
}

void AutomatonView::zoomIn()
{
    zoomAroundCentre(true);
}

void AutomatonView::zoomOut()
{
    zoomAroundCentre(false);
}

void AutomatonView::fitToView()
{
    fitAll();
}

void AutomatonView::showAutomaton(const Automaton& newAutomaton, const std::set<int>& appearing)
{
    stopAnimations();
    edgeCurves.clear();
    highlighted.clear();
    automaton = newAutomaton;
    focusState = -1;
    shapes.clear();
    usedLabelAreas.clear();
    drawnEdgePoints.clear();
    diagramScene()->clear();
    if (automaton.states.empty()) {
        showPlaceholder(tr("This automaton has no states"));
        return;
    }

    const std::vector<Edge> edges = mergeParallelTransitions();
    countDegrees(edges);
    placeStates(edges);
    std::set<std::pair<int, int>> connected;
    for (const Edge& edge : edges)
        connected.insert({edge.from, edge.to});

    // To animate, remember which items each new state and each arrow touching it created.
    std::vector<std::pair<QGraphicsItem*, QPointF>> popping;
    std::vector<QGraphicsItem*> fading;
    const bool animate = !appearing.empty();
    QSet<QGraphicsItem*> before;
    auto collectNew = [&](std::vector<QGraphicsItem*>& into) {
        const QSet<QGraphicsItem*> now = topLevelItems(diagramScene());
        for (QGraphicsItem* item : now) {
            if (!before.contains(item))
                into.push_back(item);
        }
        before = now;
    };

    for (const State& state : automaton.states) {
        drawState(state);
        if (animate && appearing.count(state.id))
            popping.push_back({shapes[state.id].body, centres[state.id]});
    }
    if (animate)
        before = topLevelItems(diagramScene());
    drawStartArrow();
    if (animate && appearing.count(automaton.startState))
        collectNew(fading);
    else if (animate)
        before = topLevelItems(diagramScene());
    // Self-loop labels have a fixed place, so they go first; other labels then avoid them.
    auto touchesNew = [&](const Edge& edge) {
        return appearing.count(edge.from) > 0 || appearing.count(edge.to) > 0;
    };
    for (const Edge& edge : edges) {
        if (edge.from != edge.to)
            continue;
        drawSelfLoop(edge);
        if (animate) {
            std::vector<QGraphicsItem*> added;
            collectNew(added);
            if (touchesNew(edge))
                fading.insert(fading.end(), added.begin(), added.end());
        }
    }
    // Drawing order: straight arrows first (they have no choice), then the bent ones from
    // short to long, so every bent edge knows what it has to keep away from.
    std::vector<std::pair<qreal, Edge>> ordered;
    for (const Edge& edge : edges) {
        if (edge.from == edge.to)
            continue;
        const bool hasReverse = connected.count({edge.to, edge.from}) > 0;
        const qreal length = QLineF(centres[edge.from], centres[edge.to]).length();
        ordered.push_back({canBeStraight(edge, hasReverse) ? length : length + 1e6, edge});
    }
    std::stable_sort(ordered.begin(), ordered.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [key, edge] : ordered) {
        drawEdge(edge, connected.count({edge.to, edge.from}) > 0);
        if (animate) {
            std::vector<QGraphicsItem*> added;
            collectNew(added);
            if (touchesNew(edge))
                fading.insert(fading.end(), added.begin(), added.end());
        }
    }
    finishDrawing();
    if (animate)
        startAppearance(popping, fading);
}

// New states grow from 40 % to full size with a small overshoot; the arrows touching them fade
// in during the second half, so the eye sees the state first and then how it is connected.
void AutomatonView::startAppearance(const std::vector<std::pair<QGraphicsItem*, QPointF>>& popping,
                                    const std::vector<QGraphicsItem*>& fading)
{
    for (const auto& [item, centre] : popping) {
        item->setTransformOriginPoint(centre);
        item->setScale(0.4);
        item->setOpacity(0);
    }
    for (QGraphicsItem* item : fading)
        item->setOpacity(0);

    appearance = new QVariantAnimation(this);
    appearance->setDuration(APPEAR_MS);
    appearance->setStartValue(0.0);
    appearance->setEndValue(1.0);
    connect(appearance, &QVariantAnimation::valueChanged, this, [popping, fading](const QVariant& value) {
        const qreal t = value.toReal();
        const qreal grown = QEasingCurve(QEasingCurve::OutBack).valueForProgress(qMin<qreal>(1, t * 1.4));
        for (const auto& [item, centre] : popping) {
            item->setScale(0.4 + 0.6 * grown);
            item->setOpacity(qMin<qreal>(1, t * 2.5));
        }
        for (QGraphicsItem* item : fading)
            item->setOpacity(qBound<qreal>(0, (t - 0.35) / 0.65, 1));
    });
    appearance->start();
}

void AutomatonView::removeHalos()
{
    for (QGraphicsItem* halo : halos) {
        diagramScene()->removeItem(halo);
        delete halo;
    }
    halos.clear();
}

QColor AutomatonView::groupColour(int group)
{
    const int colourCount = int(sizeof(GROUP_COLOURS) / sizeof(GROUP_COLOURS[0]));
    return GROUP_COLOURS[((group % colourCount) + colourCount) % colourCount];
}

void AutomatonView::showMessage(const QString& text)
{
    clear();
    showPlaceholder(text);
}

void AutomatonView::setGroups(const std::vector<int>& groupOf)
{
    for (auto& [id, shape] : shapes) {
        const bool hasGroup = id < int(groupOf.size()) && groupOf[id] >= 0;
        shape.groupColour = hasGroup ? groupColour(groupOf[id]) : QColor();
        paintState(shape, highlighted.count(id) > 0);
    }
}

// One dot per move, all travelling at the same time (an NFA makes several moves at once).
void AutomatonView::animateMoves(const std::vector<std::pair<int, int>>& moves, int durationMs)
{
    if (travel) {
        travel->stop();
        travel->deleteLater();
        travel = nullptr;
    }
    for (QGraphicsItem* token : tokens) {
        diagramScene()->removeItem(token);
        delete token;
    }
    tokens.clear();

    std::vector<QPainterPath> paths;
    for (const auto& move : moves) {
        const auto curve = edgeCurves.find(move);
        if (curve == edgeCurves.end())
            continue;
        auto* dot = diagramScene()->addEllipse(-7, -7, 14, 14, QPen(Qt::white, 2.5), Theme::accent);
        dot->setZValue(Z_TOKEN);
        dot->setPos(curve->second.pointAtPercent(0));
        tokens.push_back(dot);
        paths.push_back(curve->second);
    }
    if (tokens.empty())
        return;

    travel = new QVariantAnimation(this);
    travel->setDuration(durationMs);
    travel->setStartValue(0.0);
    travel->setEndValue(1.0);
    travel->setEasingCurve(QEasingCurve::InOutCubic);
    const std::vector<QGraphicsItem*> dots = tokens;
    connect(travel, &QVariantAnimation::valueChanged, this, [dots, paths](const QVariant& value) {
        for (size_t i = 0; i < dots.size(); ++i)
            dots[i]->setPos(paths[i].pointAtPercent(value.toReal()));
    });
    // The dots disappear once they have arrived; the new state is then highlighted instead.
    connect(travel, &QVariantAnimation::finished, this, [this]() {
        for (QGraphicsItem* token : tokens) {
            diagramScene()->removeItem(token);
            delete token;
        }
        tokens.clear();
    });
    travel->start();
}

// Measures every state and asks AutomatonLayout where to put it.
void AutomatonView::placeStates(const std::vector<Edge>& edges)
{
    const qreal selfLoopRoom = LOOP_HEIGHT * 0.75 + labelSize("a").height() + 6;
    std::vector<LayoutState> layoutStates;
    sizes.clear();
    for (const State& state : automaton.states) {
        sizes.push_back(stateSize(state));
        layoutStates.push_back({sizes.back(), 0});
    }
    std::vector<LayoutEdge> layoutEdges;
    for (const Edge& edge : edges) {
        layoutEdges.push_back({edge.from, edge.to, labelSize(edge.label).width()});
        if (edge.from == edge.to)
            layoutStates[edge.from].roomAbove = selfLoopRoom;
    }
    AutomatonLayout layout(layoutStates, layoutEdges, automaton.startState);
    centres = layout.computeCentres();
}

void AutomatonView::highlightStates(const std::set<int>& stateIds)
{
    highlighted = stateIds;
    for (auto& [id, shape] : shapes)
        paintState(shape, stateIds.count(id) > 0);

    // A soft glow behind each highlighted state, breathing slowly (see the pulse animation).
    removeHalos();
    for (int id : stateIds) {
        if (id < 0 || id >= int(centres.size()))
            continue;
        const QRectF rect = stateRect(id).adjusted(-HALO_GROWTH, -HALO_GROWTH, HALO_GROWTH, HALO_GROWTH);
        const qreal radius = cornerRadius(id) + HALO_GROWTH;
        QPainterPath glow;
        glow.addRoundedRect(rect, radius, radius);
        QColor colour = Theme::accent;
        colour.setAlpha(70);
        auto* halo = diagramScene()->addPath(glow, Qt::NoPen, colour);
        halo->setZValue(Z_HALO);
        halo->setTransformOriginPoint(centres[id]);
        halos.push_back(halo);
    }
    if (halos.empty())
        pulse->stop();
    else if (pulse->state() != QAbstractAnimation::Running)
        pulse->start();
    // When only part of the automaton is on screen, scroll to the highlighted state.
    focusState = stateIds.empty() ? -1 : *stateIds.begin();
    if (isZoomedIn() && focusState >= 0 && focusState < int(centres.size()))
        ensureVisible(stateRect(focusState), 60, 60);
}

std::vector<AutomatonView::Edge> AutomatonView::mergeParallelTransitions() const
{
    const int stateCount = static_cast<int>(automaton.states.size());
    std::map<std::pair<int, int>, size_t> indexOf;
    std::vector<Edge> edges;
    std::vector<QStringList> symbols;
    for (const Transition& t : automaton.transitions) {
        if (t.from < 0 || t.from >= stateCount || t.to < 0 || t.to >= stateCount)
            continue;
        const QString symbol = QString::fromStdString(t.symbol);
        const auto key = std::make_pair(t.from, t.to);
        if (indexOf.count(key) == 0) {
            indexOf[key] = edges.size();
            edges.push_back({t.from, t.to, QString()});
            symbols.emplace_back();
        }
        QStringList& list = symbols[indexOf[key]];
        if (!list.contains(symbol))
            list.append(symbol);
    }
    for (size_t i = 0; i < edges.size(); ++i)
        edges[i].label = symbols[i].join(", ");
    return edges;
}

void AutomatonView::countDegrees(const std::vector<Edge>& edges)
{
    outDegree.assign(automaton.states.size(), 0);
    inDegree.assign(automaton.states.size(), 0);
    for (const Edge& edge : edges) {
        if (edge.from != edge.to) {
            ++outDegree[edge.from];
            ++inDegree[edge.to];
        }
    }
}

// Long set labels such as "{q0,q1,q2,q4,q5,q7}" are cut after a comma into lines of similar
// length, so a big state becomes a compact box instead of a long bar. The state's note (the
// NFA set of a DFA state) comes on the lines under its label.
QStringList AutomatonView::labelLines(const State& state) const
{
    QStringList lines = splitAtCommas(QString::fromStdString(state.label));
    if (!state.note.empty())
        lines += splitAtCommas(QString::fromStdString(state.note));
    return lines;
}

QStringList AutomatonView::splitAtCommas(const QString& label)
{
    const int maxSingleLine = 16;
    if (label.size() <= maxSingleLine || !label.contains(','))
        return {label};

    const int length = static_cast<int>(label.size());
    const int lineCount = (length + maxSingleLine - 1) / maxSingleLine;
    const int targetLength = length / lineCount;
    QStringList lines{QString()};
    for (const QString& part : label.split(',')) {
        if (lines.last().size() >= targetLength)
            lines.append(QString());
        lines.last() += part + ',';
    }
    lines.last().chop(1);   // the label itself does not end with a comma
    return lines;
}

// Short labels ("q3", "id") fit in a circle; longer ones ("{0,1,3,7}") get a rounded box at
// least as tall as a circle, so the drawing keeps one rhythm.
QSizeF AutomatonView::stateSize(const State& state) const
{
    const QFontMetricsF metrics(stateFont());
    const QStringList lines = labelLines(state);
    qreal textWidth = 0;
    for (const QString& line : lines)
        textWidth = qMax(textWidth, metrics.horizontalAdvance(line));
    const qreal padding = state.isAccepting ? 20 + 2 * RING_GAP : 20;

    const qreal circle = qMax(STATE_HEIGHT, textWidth + padding);
    if (lines.size() == 1 && circle <= MAX_CIRCLE)
        return QSizeF(circle, circle);
    const qreal height = qMax(STATE_HEIGHT, lines.size() * metrics.height() + padding - 6);
    // The ends of the box are half-circles; half its height keeps the text clear of them.
    return QSizeF(textWidth + padding + height / 2, height);
}

QRectF AutomatonView::stateRect(int stateId) const
{
    const QSizeF size = sizes[stateId];
    return QRectF(centres[stateId] - QPointF(size.width() / 2, size.height() / 2), size);
}

// Single-line states are circles or pills (corner radius = half the height); taller boxes
// with a several-line label get gentler corners so they do not look like balloons.
qreal AutomatonView::cornerRadius(int stateId) const
{
    const QSizeF size = sizes[stateId];
    const bool singleLine = size.height() <= STATE_HEIGHT || size.width() == size.height();
    return singleLine ? size.height() / 2 : BOX_RADIUS;
}

// Where a ray from the state's centre towards `towards` leaves its rounded outline: first hit
// the bounding rectangle; if that point lies in a rounded corner, hit the corner's circle
// instead. (A circle is the special case where the whole outline is one corner.)
QPointF AutomatonView::boundaryPoint(int stateId, const QPointF& towards) const
{
    const QPointF centre = centres[stateId];
    const QPointF dir = towards == centre ? QPointF(1, 0) : towards - centre;
    const qreal halfWidth = sizes[stateId].width() / 2;
    const qreal halfHeight = sizes[stateId].height() / 2;
    const qreal radius = cornerRadius(stateId);

    const qreal tSide = dir.x() != 0 ? halfWidth / qAbs(dir.x()) : 1e9;
    const qreal tTop = dir.y() != 0 ? halfHeight / qAbs(dir.y()) : 1e9;
    const QPointF onRectangle = dir * qMin(tSide, tTop);
    const QPointF cornerCentre((dir.x() >= 0 ? 1 : -1) * (halfWidth - radius),
                               (dir.y() >= 0 ? 1 : -1) * (halfHeight - radius));
    if (qAbs(onRectangle.x()) <= qAbs(cornerCentre.x()) || qAbs(onRectangle.y()) <= qAbs(cornerCentre.y()))
        return centre + onRectangle;

    // Solve |t * dir - cornerCentre| = radius for the positive t.
    const qreal a = QPointF::dotProduct(dir, dir);
    const qreal b = -2 * QPointF::dotProduct(dir, cornerCentre);
    const qreal c = QPointF::dotProduct(cornerCentre, cornerCentre) - radius * radius;
    const qreal t = (-b + qSqrt(qMax<qreal>(0, b * b - 4 * a * c))) / (2 * a);
    return centre + dir * t;
}

void AutomatonView::drawState(const State& state)
{
    const QRectF rect = stateRect(state.id);
    const qreal radius = cornerRadius(state.id);
    StateShape shape;

    QPainterPath outline;
    outline.addRoundedRect(rect, radius, radius);
    shape.body = diagramScene()->addPath(outline);
    shape.body->setZValue(Z_STATE);

    if (state.isAccepting) {
        QPainterPath ring;
        const QRectF inner = rect.adjusted(RING_GAP, RING_GAP, -RING_GAP, -RING_GAP);
        ring.addRoundedRect(inner, radius - RING_GAP, radius - RING_GAP);
        shape.innerRing = new QGraphicsPathItem(ring, shape.body);
    }

    const QStringList lines = labelLines(state);
    const qreal lineHeight = QFontMetricsF(stateFont()).height();
    qreal y = rect.center().y() - lineHeight * (lines.size() - 1) / 2;
    shape.mainLineCount = int(splitAtCommas(QString::fromStdString(state.label)).size());
    for (const QString& line : lines) {
        auto* text = new QGraphicsSimpleTextItem(line, shape.body);
        text->setFont(stateFont());
        centreText(text, QPointF(rect.center().x(), y));
        shape.labelLines.push_back(text);
        y += lineHeight;
    }

    shape.body->setToolTip(stateToolTip(state));
    paintState(shape, false);
    shapes[state.id] = shape;
}

QString AutomatonView::stateToolTip(const State& state) const
{
    QString tip = tr("State %1").arg(QString::fromStdString(state.label));
    if (state.id == automaton.startState)
        tip += tr(" — start");
    if (state.isAccepting && state.acceptToken.empty())
        tip += tr(" — accepting");
    else if (state.isAccepting)
        tip += tr(" — accepts %1").arg(QString::fromStdString(state.acceptToken));
    return tip;
}

void AutomatonView::paintState(StateShape& shape, bool highlighted)
{
    const QColor fill = shape.groupColour.isValid() ? shape.groupColour : Theme::surface;
    shape.body->setBrush(highlighted ? Theme::accent : fill);
    shape.body->setPen(linePen(highlighted ? Theme::accentDark : Theme::textSecondary, STATE_LINE_WIDTH));
    if (shape.innerRing) {
        shape.innerRing->setBrush(Qt::NoBrush);
        shape.innerRing->setPen(linePen(highlighted ? QColor(Qt::white) : Theme::textSecondary, 1.2));
    }
    for (size_t i = 0; i < shape.labelLines.size(); ++i) {
        const bool isNote = int(i) >= shape.mainLineCount;
        const QColor normal = isNote ? Theme::textSecondary : Theme::textPrimary;
        shape.labelLines[i]->setBrush(highlighted ? QColor(Qt::white) : normal);
    }
}

void AutomatonView::drawStartArrow()
{
    const int start = automaton.startState;
    if (start < 0 || start >= static_cast<int>(centres.size()))
        return;
    const QPointF tip = boundaryPoint(start, centres[start] - QPointF(1, 0));
    const QPointF tail = tip - QPointF(START_ARROW_LENGTH, 0);
    QPainterPath line(tail);
    line.lineTo(tip - QPointF(ARROW_LENGTH * 0.6, 0));
    diagramScene()->addPath(line, linePen(Theme::diagramLine, EDGE_LINE_WIDTH))->setZValue(Z_EDGE);
    rememberEdge(line, 0, 1);
    drawArrowHead(tip, tail);
}

// The control point of a quadratic Bézier curve from one state to another. `bend` is how far
// the middle of the curve moves sideways (0 = straight line). The side is measured relative to
// the direction of travel, so the edges a→b and b→a, both bent by +x, end up on opposite sides.
QPointF AutomatonView::controlPoint(int from, int to, qreal bend) const
{
    const QPointF p = centres[from];
    const QPointF q = centres[to];
    const QPointF normal = unitVector(QPointF(p.y() - q.y(), q.x() - p.x()));
    // The middle of a quadratic curve is halfway to its control point, hence the factor 2.
    return (p + q) / 2 + normal * (2 * bend);
}

QPainterPath AutomatonView::curveBetween(int from, int to, qreal bend) const
{
    const QPointF control = controlPoint(from, to, bend);
    const QPointF start = boundaryPoint(from, control);
    const QPointF tip = boundaryPoint(to, control);
    // Stop the line inside the arrow head so the stroke does not blunt its sharp tip.
    const QPointF end = tip - unitVector(tip - control) * (ARROW_LENGTH * 0.6);
    QPainterPath curve(start);
    curve.quadTo(control, end);
    return curve;
}

// How many other states the curve passes through (checked on sample points along it).
int AutomatonView::statesCrossed(const QPainterPath& curve, int from, int to) const
{
    const int samples = 24;
    int crossed = 0;
    for (int id = 0; id < static_cast<int>(centres.size()); ++id) {
        if (id == from || id == to)
            continue;
        const QRectF area = stateRect(id).adjusted(-CLEARANCE, -CLEARANCE, CLEARANCE, CLEARANCE);
        for (int i = 1; i < samples; ++i) {
            if (area.contains(curve.pointAtPercent(static_cast<qreal>(i) / samples))) {
                ++crossed;
                break;
            }
        }
    }
    return crossed;
}

// How many edges drawn so far come closer than EDGE_SPACING to the middle part of the curve.
// The ends are left out: near a state every arrow comes close to its neighbours.
int AutomatonView::edgesTooClose(const QPainterPath& curve) const
{
    const std::vector<QPointF> ours = samplePoints(curve, 0.2, 0.8);
    int close = 0;
    for (const std::vector<QPointF>& other : drawnEdgePoints) {
        bool found = false;
        for (size_t i = 0; i < ours.size() && !found; ++i) {
            for (size_t j = 0; j < other.size() && !found; ++j)
                found = QLineF(ours[i], other[j]).length() < EDGE_SPACING;
        }
        close += found ? 1 : 0;
    }
    return close;
}

void AutomatonView::rememberEdge(const QPainterPath& curve, qreal firstPart, qreal lastPart)
{
    drawnEdgePoints.push_back(samplePoints(curve, firstPart, lastPart));
}

// A straight arrow is used when the edge has no partner in the other direction, its states are
// not in the same column, and the line does not run through another state.
bool AutomatonView::canBeStraight(const Edge& edge, bool hasReverse) const
{
    const bool sameColumn = qAbs(centres[edge.from].x() - centres[edge.to].x()) < 1;
    return !hasReverse && !sameColumn &&
           statesCrossed(curveBetween(edge.from, edge.to, 0), edge.from, edge.to) == 0;
}

// Edge routing: try a straight line first, then bend more and more (alternating sides) until
// the curve no longer runs through another state. A bent curve must also keep its distance
// from the edges drawn before it, so two arcs over the same states do not merge into one.
// When both directions exist, both edges are always bent so the two arrows sit side by side
// instead of on top of each other.
void AutomatonView::drawEdge(const Edge& edge, bool hasReverse)
{
    // Two states in the same column are joined by an arc out to the side, never by a short
    // vertical stub with no room for its label.
    const bool sameColumn = qAbs(centres[edge.from].x() - centres[edge.to].x()) < 1;
    const std::vector<qreal> twoWayBends = {0.9, 1.5, 2.2, 3.2, 4.5};
    const std::vector<qreal> sideBends = {1.5, -1.5, 2.5, -2.5, 3.5, -3.5, 5, -5};
    const std::vector<qreal> oneWayBends = {0, 1, -1, 2, -2, 3, -3, 4.5, -4.5, 6, -6};
    const std::vector<qreal>& attempts = hasReverse ? twoWayBends : sameColumn ? sideBends : oneWayBends;

    // Each attempt gets a cost: crossing a state is far worse than running close to another
    // edge, which is worse than bending a little more. A straight line is only judged on
    // states: fans of straight arrows (the lexer's start state) are fine.
    qreal bestBend = attempts.front() * BEND_STEP;
    qreal lowestCost = 1e9;
    for (qreal attempt : attempts) {
        const qreal bend = attempt * BEND_STEP;
        const QPainterPath curve = curveBetween(edge.from, edge.to, bend);
        const int conflicts = 1000 * statesCrossed(curve, edge.from, edge.to) +
                              (bend != 0 ? 4 * edgesTooClose(curve) : 0);
        const qreal cost = conflicts + qAbs(attempt);
        if (cost < lowestCost) {
            lowestCost = cost;
            bestBend = bend;
        }
        // Attempts only get bigger from here, so a conflict-free one cannot be beaten.
        if (conflicts == 0)
            break;
    }

    const QPainterPath curve = curveBetween(edge.from, edge.to, bestBend);
    edgeCurves[{edge.from, edge.to}] = curve;
    diagramScene()->addPath(curve, linePen(Theme::diagramLine, EDGE_LINE_WIDTH))->setZValue(Z_EDGE);
    rememberEdge(curve, 0.2, 0.8);
    const QPointF control = controlPoint(edge.from, edge.to, bestBend);
    drawArrowHead(boundaryPoint(edge.to, control), control);
    drawEdgeLabel(edge, curve);
}

// A self-loop normally sits on top of its state. It moves underneath when more arrows leave
// through the top than through the bottom, provided no other state is in the way below.
bool AutomatonView::selfLoopGoesBelow(int stateId) const
{
    int upward = 0;
    int downward = 0;
    for (const Transition& t : automaton.transitions) {
        if (t.from == t.to || (t.from != stateId && t.to != stateId))
            continue;
        const int other = t.from == stateId ? t.to : t.from;
        const QPointF dir = centres[other] - centres[stateId];
        const bool mostlyVertical = qAbs(dir.y()) > qAbs(dir.x()) * 0.5;
        if (mostlyVertical && dir.y() < 0)
            ++upward;
        else if (mostlyVertical)
            ++downward;
    }
    if (upward <= downward)
        return false;

    const QRectF state = stateRect(stateId);
    const QRectF room(state.left(), state.bottom(), state.width(), LOOP_HEIGHT + labelSize("a").height() + 4);
    for (size_t id = 0; id < centres.size(); ++id) {
        if (static_cast<int>(id) != stateId && room.intersects(stateRect(static_cast<int>(id))))
            return false;
    }
    return true;
}

// A self-loop is a small cubic curve leaving the state and coming back to it.
void AutomatonView::drawSelfLoop(const Edge& edge)
{
    const int id = edge.from;
    const qreal side = selfLoopGoesBelow(id) ? 1 : -1;   // +1 = below, -1 = above (y grows down)
    const QPointF centre = centres[id];
    const QPointF leave = boundaryPoint(id, centre + QPointF(-0.45, side));
    const QPointF arrive = boundaryPoint(id, centre + QPointF(0.45, side));
    const QPointF control1 = leave + QPointF(-14, side * LOOP_HEIGHT);
    const QPointF control2 = arrive + QPointF(14, side * LOOP_HEIGHT);

    QPainterPath loop(leave);
    loop.cubicTo(control1, control2, arrive - unitVector(arrive - control2) * (ARROW_LENGTH * 0.6));
    edgeCurves[{id, id}] = loop;
    diagramScene()->addPath(loop, linePen(Theme::diagramLine, EDGE_LINE_WIDTH))->setZValue(Z_EDGE);
    rememberEdge(loop, 0, 1);
    drawArrowHead(arrive, control2);

    // The far end of a cubic curve with equal control offsets is at 3/4 of that offset.
    const QSizeF size = labelSize(edge.label);
    const qreal loopEnd = leave.y() + side * LOOP_HEIGHT * 0.75;
    const qreal labelTop = side < 0 ? loopEnd - size.height() - 2 : loopEnd + 2;
    drawLabelAt(edge.label, QRectF(QPointF(centre.x() - size.width() / 2, labelTop), size));
}

void AutomatonView::drawArrowHead(const QPointF& tip, const QPointF& comingFrom)
{
    const QPointF along = unitVector(tip - comingFrom);
    const QPointF across(-along.y(), along.x());
    const QPointF base = tip - along * ARROW_LENGTH;
    const QPolygonF head({tip, base + across * ARROW_HALF_WIDTH, base - across * ARROW_HALF_WIDTH});
    auto* item = diagramScene()->addPolygon(head, Qt::NoPen, Theme::diagramLine);
    item->setZValue(Z_EDGE);
}

QSizeF AutomatonView::labelSize(const QString& text) const
{
    const QFontMetricsF metrics(edgeLabelFont());
    return QSizeF(metrics.horizontalAdvance(text) + 12, metrics.height() + 4);
}

// Total area (in square pixels) that a label placed at `area` would cover of states and of
// labels drawn before. 0 means the spot is free.
qreal AutomatonView::labelOverlap(const QRectF& area) const
{
    qreal overlap = 0;
    for (size_t id = 0; id < centres.size(); ++id) {
        const QRectF covered = area & stateRect(static_cast<int>(id)).adjusted(-3, -3, 3, 3);
        overlap += covered.width() * covered.height();
    }
    for (const QRectF& used : usedLabelAreas) {
        const QRectF covered = area & used.adjusted(-2, -2, 2, 2);
        overlap += covered.width() * covered.height();
    }
    return overlap;
}

// The label slides along its curve to the first spot that touches neither a state nor
// another label. It starts on the quiet side of the edge: when many arrows leave the source
// (the lexer's start state) they are spread out near their targets, so the label goes there;
// when many arrows enter the target, near the source.
void AutomatonView::drawEdgeLabel(const Edge& edge, const QPainterPath& curve)
{
    qreal preferred = 0.5;
    if (outDegree[edge.from] > inDegree[edge.to] + 2)
        preferred = 0.68;
    else if (inDegree[edge.to] > outDegree[edge.from] + 2)
        preferred = 0.32;
    const std::vector<qreal> shifts = {0, -0.08, 0.08, -0.16, 0.16, -0.24, 0.24, -0.32, 0.32};

    const QSizeF size = labelSize(edge.label);
    QRectF best;
    qreal bestOverlap = -1;
    for (qreal shift : shifts) {
        const qreal t = preferred + shift;
        if (t < 0.12 || t > 0.88)
            continue;
        const QPointF centre = curve.pointAtPercent(t);
        const QRectF area(centre - QPointF(size.width() / 2, size.height() / 2), size);
        const qreal overlap = labelOverlap(area);
        if (bestOverlap < 0 || overlap < bestOverlap) {
            best = area;
            bestOverlap = overlap;
        }
        if (overlap == 0)
            break;
    }
    drawLabelAt(edge.label, best);
}

void AutomatonView::drawLabelAt(const QString& text, const QRectF& area)
{
    QPainterPath pill;
    pill.addRoundedRect(area, area.height() / 2, area.height() / 2);
    auto* background = diagramScene()->addPath(pill, QPen(Theme::border, 1), Theme::surface);
    background->setZValue(Z_LABEL);

    auto* label = new QGraphicsSimpleTextItem(text, background);
    label->setFont(edgeLabelFont());
    label->setBrush(Theme::textPrimary);
    centreText(label, area.center());
    usedLabelAreas.push_back(area);
}
