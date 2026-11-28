// DiagramView.h
// Common base of the two drawing widgets (AutomatonView, ParseTreeView): a QGraphicsView
// that owns its scene, zooms with Ctrl + mouse wheel, pans by dragging and can fit the
// whole drawing into the window.
#pragma once

#include <QGraphicsView>

class QGraphicsScene;

class DiagramView : public QGraphicsView {
    Q_OBJECT
public:
    explicit DiagramView(QWidget* parent = nullptr);

public slots:
    void fitAll();     // shows the whole drawing (never enlarged past 100 %)
    void zoomIn();
    void zoomOut();

protected:
    QGraphicsScene* diagramScene() const { return canvas; }

    // Removes everything and shows a short grey message in the middle of the view.
    void showPlaceholder(const QString& text);

    // To be called after a drawing is complete: sets the scrollable area to the items plus
    // a margin, then shows it (fitted, or at a readable zoom, see setReadableZoom).
    void finishDrawing();

    // A big drawing fitted into the window can be too small to read. When the fitted zoom is
    // below `threshold`, the view starts at zoom `scale` instead, with startingPoint() in the
    // middle. The Fit button still shows the whole drawing.
    void setReadableZoom(qreal threshold, qreal scale);
    virtual QPointF startingPoint() const;   // default: the centre of the drawing

    // True while the view shows only a part of the drawing.
    bool isZoomedIn() const;

    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    // Fitted: the whole drawing, re-fitted on every resize. Readable: set by finishDrawing,
    // re-applied on resize (the first resize happens when a tab is shown for the first time).
    // Manual: the user zoomed by hand, so the view stays as it is.
    enum class Mode { Fitted, Readable, Manual };

    void fitDrawing();
    void showReadable();
    void zoomBy(qreal factor);

    QGraphicsScene* canvas;   // named so it does not hide QGraphicsView::scene()
    Mode mode = Mode::Readable;
    qreal readableThreshold = 0;   // 0: always fit
    qreal readableScale = 1;
};
