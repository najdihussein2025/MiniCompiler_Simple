// Explainer3DView.cpp
#include "Explainer3DView.h"

#include "SceneModel.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QStringList>

Explainer3DView::Explainer3DView(QWidget* parent) : QQuickWidget(parent), model(new SceneModel(this))
{
    setResizeMode(QQuickWidget::SizeRootObjectToView);
    setClearColor(Qt::black);
    setMinimumSize(320, 240);
    // Qt 6.8's QQuickWidget cannot load from a module with initial properties by itself, so
    // the root item is created here and handed over (the widget then owns both).
    auto* component = new QQmlComponent(engine(), "MiniCompiler.Explainer", "Scene", this);
    QObject* root = component->isReady()
        ? component->createWithInitialProperties({{"sceneModel", QVariant::fromValue(model)}})
        : nullptr;
    auto* item = qobject_cast<QQuickItem*>(root);
    if (item)
        setContent(component->url(), component, item);
    else
        delete root;

    ready = item != nullptr;
    if (!ready) {
        QStringList lines;
        for (const QQmlError& e : component->errors())
            lines << e.toString();
        error = lines.isEmpty() ? tr("The 3D scene could not be loaded.") : lines.join('\n');
        qWarning("3D explainer disabled: %s", qPrintable(error));
    }
}

void Explainer3DView::showAutomaton(const Automaton& automaton)
{
    model->showAutomaton(automaton);
}

void Explainer3DView::highlightStates(const std::set<int>& stateIds)
{
    model->highlightStates(stateIds);
}

void Explainer3DView::clear()
{
    model->showMessage(QString());
}

void Explainer3DView::showMessage(const QString& text)
{
    model->showMessage(text);
}

void Explainer3DView::setIdleDrift(bool enabled)
{
    if (rootObject())
        rootObject()->setProperty("idleDrift", enabled);
}
