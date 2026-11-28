// Explainer3DView.h
// The 3D view of the Automata Lab: a QQuickWidget showing the Qt Quick 3D scene
// (qml/Scene.qml), driven by an ExplainerController that the page talks to.
#pragma once

#include <QQuickWidget>

class ExplainerController;

class Explainer3DView : public QQuickWidget {
    Q_OBJECT
public:
    explicit Explainer3DView(QWidget* parent = nullptr);

    // False when the QML scene could not be loaded (missing QML plugins, no 3D support):
    // the page then keeps the 2D view. errorText() says why.
    bool isReady() const { return ready; }
    QString errorText() const { return error; }

    ExplainerController* controller() const { return control; }

    // Stops / restarts the slow idle camera drift (off for snapshots).
    void setIdleDrift(bool enabled);

signals:
    void escapePressed();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    ExplainerController* control;
    bool ready = false;
    QString error;
};
