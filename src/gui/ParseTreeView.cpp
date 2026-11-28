// ParseTreeView.cpp
#include "ParseTreeView.h"

#include "Theme.h"

#include <QFontMetricsF>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <algorithm>

namespace {

const qreal BOX_HEIGHT = 28;
const qreal BOX_PADDING = 20;      // horizontal space around the text inside a box
const qreal MIN_BOX_WIDTH = 32;
const qreal MAX_TEXT_WIDTH = 180;  // longer lexemes (string literals) are shortened with "…"
const qreal LEVEL_HEIGHT = 64;     // vertical distance between two depths
const qreal SUBTREE_GAP = 12;      // smallest horizontal space between two boxes
const qreal READABLE_SCALE = 0.55; // below this zoom the text is too small to read
const qreal START_SCALE = 0.9;     // the zoom used instead

QFont nonTerminalFont()
{
    return Theme::diagramFont(12, QFont::DemiBold);
}

QFont terminalFont()
{
    return Theme::diagramCodeFont(12);
}

bool isEpsilon(const ParseTreeNode& node)
{
    return node.label == "ε";
}

qreal boxTop(int depth)
{
    return depth * LEVEL_HEIGHT;
}

}   // namespace

ParseTreeView::ParseTreeView(QWidget* parent) : DiagramView(parent)
{
    // A real program gives hundreds of nodes: fitted, the text would be unreadable dots.
    // Then the view starts at a readable zoom near the root, and the user scrolls or presses Fit.
    setReadableZoom(READABLE_SCALE, START_SCALE);
    showPlaceholder(tr("Compile a program to see its parse tree"));
}

void ParseTreeView::clear()
{
    boxes.clear();
    showPlaceholder(tr("Compile a program to see its parse tree"));
}

void ParseTreeView::showTree(const ParseTreeNode& root)
{
    boxes.clear();
    diagramScene()->clear();
    addBox(root, 0);
    layoutSubtree(0);
    placeBoxes(0, 0);

    drawEdges();
    for (const Box& box : boxes)
        drawBox(box);
    finishDrawing();
}

int ParseTreeView::addBox(const ParseTreeNode& node, int depth)
{
    const QFontMetricsF metrics(node.isTerminal ? terminalFont() : nonTerminalFont());
    Box box;
    box.node = &node;
    box.depth = depth;
    box.text = metrics.elidedText(QString::fromStdString(node.label), Qt::ElideMiddle, MAX_TEXT_WIDTH);
    box.width = std::max(MIN_BOX_WIDTH, metrics.horizontalAdvance(box.text) + BOX_PADDING);

    const int index = static_cast<int>(boxes.size());
    boxes.push_back(box);
    for (const auto& child : node.children) {
        const int childIndex = addBox(*child, depth + 1);
        boxes[index].children.push_back(childIndex);   // `boxes` may have grown: use the index
    }
    return index;
}

// Tidy tree drawing (the idea of Reingold and Tilford): lay out every child subtree on its
// own, then put them side by side, pushing each one right just enough that its left outline
// stays SUBTREE_GAP away from the right outline of the ones already placed, at every depth.
// The parent is then centred between its first and last child.
ParseTreeView::Contour ParseTreeView::layoutSubtree(int index)
{
    const qreal halfWidth = boxes[index].width / 2;
    Contour result{{-halfWidth}, {halfWidth}};
    const std::vector<int> children = boxes[index].children;
    if (children.empty())
        return result;

    Contour placed = layoutSubtree(children.front());
    std::vector<qreal> position = {0};
    for (size_t k = 1; k < children.size(); ++k) {
        const Contour next = layoutSubtree(children[k]);
        const size_t common = std::min(placed.right.size(), next.left.size());
        qreal shift = placed.right[0] - next.left[0] + SUBTREE_GAP;
        for (size_t d = 1; d < common; ++d)
            shift = std::max(shift, placed.right[d] - next.left[d] + SUBTREE_GAP);
        position.push_back(shift);

        for (size_t d = 0; d < next.left.size(); ++d) {
            if (d < placed.left.size()) {
                placed.left[d] = std::min(placed.left[d], shift + next.left[d]);
                placed.right[d] = std::max(placed.right[d], shift + next.right[d]);
            } else {
                placed.left.push_back(shift + next.left[d]);
                placed.right.push_back(shift + next.right[d]);
            }
        }
    }

    const qreal centre = (position.front() + position.back()) / 2;
    for (size_t k = 0; k < children.size(); ++k)
        boxes[children[k]].offset = position[k] - centre;
    for (size_t d = 0; d < placed.left.size(); ++d) {
        result.left.push_back(placed.left[d] - centre);
        result.right.push_back(placed.right[d] - centre);
    }
    return result;
}

// Turns the relative offsets into absolute x positions, from the root down.
void ParseTreeView::placeBoxes(int index, qreal x)
{
    boxes[index].x = x;
    for (int child : boxes[index].children)
        placeBoxes(child, x + boxes[child].offset);
}

// Org-chart connectors: down from the parent, across above the children, down into each child.
// All of them go into one path item, which keeps a 500-node tree light to draw.
void ParseTreeView::drawEdges()
{
    QPainterPath connectors;
    for (const Box& parent : boxes) {
        if (parent.children.empty())
            continue;
        const qreal parentBottom = boxTop(parent.depth) + BOX_HEIGHT;
        const qreal busY = parentBottom + (LEVEL_HEIGHT - BOX_HEIGHT) / 2;
        const qreal firstX = boxes[parent.children.front()].x;
        const qreal lastX = boxes[parent.children.back()].x;

        connectors.moveTo(parent.x, parentBottom);
        connectors.lineTo(parent.x, busY);
        connectors.moveTo(firstX, busY);
        connectors.lineTo(lastX, busY);
        for (int child : parent.children) {
            connectors.moveTo(boxes[child].x, busY);
            connectors.lineTo(boxes[child].x, boxTop(parent.depth + 1));
        }
    }
    QPen pen(Theme::borderStrong, 1.2);
    pen.setCapStyle(Qt::FlatCap);
    diagramScene()->addPath(connectors, pen);
}

void ParseTreeView::drawBox(const Box& box)
{
    const ParseTreeNode& node = *box.node;
    const QRectF rect(box.x - box.width / 2, boxTop(box.depth), box.width, BOX_HEIGHT);
    QPainterPath outline;
    outline.addRoundedRect(rect, 6, 6);

    auto* shape = diagramScene()->addPath(outline);
    auto* text = new QGraphicsSimpleTextItem(box.text, shape);
    if (isEpsilon(node)) {
        shape->setPen(Qt::NoPen);
        shape->setBrush(Theme::windowBackground);
        text->setFont(terminalFont());
        text->setBrush(Theme::textMuted);
        shape->setToolTip(tr("ε — this production derived the empty string"));
    } else if (node.isTerminal) {
        shape->setPen(Qt::NoPen);
        shape->setBrush(Theme::accentSoft);
        text->setFont(terminalFont());
        text->setBrush(Theme::accentDark);
        shape->setToolTip(tr("Token %1 (line %2)").arg(QString::fromStdString(node.label)).arg(node.line));
    } else {
        shape->setPen(QPen(Theme::accent, 1.4));
        shape->setBrush(Theme::surface);
        text->setFont(nonTerminalFont());
        text->setBrush(Theme::textPrimary);
        shape->setToolTip(tr("Non-terminal <%1>").arg(QString::fromStdString(node.label)));
    }
    const QRectF textBox = text->boundingRect();
    text->setPos(rect.center().x() - textBox.width() / 2, rect.center().y() - textBox.height() / 2);
}

// Where a zoomed-in view starts: the top of the tree, from its left edge (the first tokens of
// the program, read left to right) when the root still fits in the window that way, otherwise
// with the root in the middle.
QPointF ParseTreeView::startingPoint() const
{
    if (boxes.empty())
        return DiagramView::startingPoint();
    const QRectF drawing = diagramScene()->sceneRect();
    const QSizeF visible = mapToScene(viewport()->rect()).boundingRect().size();
    const qreal rootX = boxes.front().x;
    const qreal leftAligned = drawing.left() + visible.width() / 2;
    const bool rootVisible = rootX + boxes.front().width / 2 < drawing.left() + visible.width();
    return {rootVisible ? leftAligned : rootX, drawing.top() + visible.height() / 2};
}
