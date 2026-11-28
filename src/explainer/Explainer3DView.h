// Explainer3DView.h
// The 3D view of the Automata Lab: a QQuickWidget showing the Qt Quick 3D scene
// (qml/Scene.qml) of a SceneModel. It has the same small interface as the 2D AutomatonView,
// so the page can drive both the same way.
#pragma once

#include "../core/automata/Automaton.h"

#include <QQuickWidget>
#include <set>

class SceneModel;

class Explainer3DView : public QQuickWidget {
    Q_OBJECT
public:
    explicit Explainer3DView(QWidget* parent = nullptr);

    // False when the QML scene could not be loaded (missing QML plugins, no 3D support):
    // the page then keeps the 2D view. errorText() says why.
    bool isReady() const { return ready; }
    QString errorText() const { return error; }

    void showAutomaton(const Automaton& automaton);
    void highlightStates(const std::set<int>& stateIds);
    void clear();
    void showMessage(const QString& text);

    // Stops / restarts the slow idle camera drift (off for snapshots).
    void setIdleDrift(bool enabled);

private:
    SceneModel* model;
    bool ready = false;
    QString error;
};
