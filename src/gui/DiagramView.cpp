// DiagramView.cpp
#include "DiagramView.h"

#include "Theme.h"

#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QWheelEvent>
#include <QtMath>

namespace {

const qreal SCENE_MARGIN = 32;
const qreal MIN_SCALE = 0.05;
const qreal MAX_SCALE = 4.0;
const qreal ZOOM_STEP = 1.2;

}   // namespace

DiagramView::DiagramView(QWidget* parent)
    : QGraphicsView(parent), canvas(new QGraphicsScene(this))
{
    setScene(canvas);
    canvas->setBackgroundBrush(Theme::surface);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                   QPainter::SmoothPixmapTransform);
    setDragMode(QGraphicsView::ScrollHandDrag);
    // Zoom around the mouse pointer, keep the centre when the window is resized.
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    setMinimumSize(200, 150);
}

void DiagramView::fitAll()
{
    mode = Mode::Fitted;
    fitDrawing();
}

void DiagramView::fitDrawing()
{
    // The scene rect is the drawing plus its margin, so fitting it leaves no scroll bars.
    const QRectF drawing = canvas->sceneRect();
    if (drawing.isEmpty())
        return;
    fitInView(drawing, Qt::KeepAspectRatio);
    // A small automaton would otherwise be blown up to fill the window; 100 % is enough.
    if (transform().m11() > 1.0)
        setTransform(QTransform());
    centerOn(drawing.center());
}

void DiagramView::zoomIn()
{
    zoomBy(ZOOM_STEP);
}

void DiagramView::zoomOut()
{
    zoomBy(1.0 / ZOOM_STEP);
}

void DiagramView::zoomBy(qreal factor)
{
    mode = Mode::Manual;
    const qreal current = transform().m11();
    const qreal target = qBound(MIN_SCALE, current * factor, MAX_SCALE);
    scale(target / current, target / current);
}

void DiagramView::setReadableZoom(qreal threshold, qreal scale)
{
    readableThreshold = threshold;
    readableScale = scale;
}

QPointF DiagramView::startingPoint() const
{
    return canvas->sceneRect().center();
}

bool DiagramView::isZoomedIn() const
{
    return mode != Mode::Fitted && transform().m11() < 1.0 &&
           !mapToScene(viewport()->rect()).boundingRect().contains(canvas->sceneRect());
}

void DiagramView::showReadable()
{
    fitDrawing();
    if (transform().m11() >= readableThreshold)
        return;
    setTransform(QTransform::fromScale(readableScale, readableScale));
    centerOn(startingPoint());
}

void DiagramView::showPlaceholder(const QString& text)
{
    canvas->clear();
    auto* message = canvas->addSimpleText(text, Theme::diagramFont(14));
    message->setBrush(Theme::textMuted);
    message->setPos(-message->boundingRect().width() / 2, -message->boundingRect().height() / 2);
    finishDrawing();
}

void DiagramView::finishDrawing()
{
    const QRectF drawing = canvas->itemsBoundingRect();
    canvas->setSceneRect(drawing.adjusted(-SCENE_MARGIN, -SCENE_MARGIN, SCENE_MARGIN, SCENE_MARGIN));
    mode = Mode::Readable;
    showReadable();
}

void DiagramView::wheelEvent(QWheelEvent* event)
{
    if (!(event->modifiers() & Qt::ControlModifier)) {
        QGraphicsView::wheelEvent(event);   // plain wheel scrolls as usual
        return;
    }
    // One wheel notch is 120 units; a notch zooms by ZOOM_STEP, touchpads give smaller steps.
    const qreal notches = event->angleDelta().y() / 120.0;
    zoomBy(qPow(ZOOM_STEP, notches));
    event->accept();
}

void DiagramView::resizeEvent(QResizeEvent* event)
{
    QGraphicsView::resizeEvent(event);
    if (mode == Mode::Fitted)
        fitDrawing();
    else if (mode == Mode::Readable)
        showReadable();
}
