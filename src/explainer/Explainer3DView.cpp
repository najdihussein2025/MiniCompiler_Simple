// Explainer3DView.cpp
#include "Explainer3DView.h"

#include "ExplainerController.h"

#include <QKeyEvent>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QStringList>

Explainer3DView::Explainer3DView(QWidget* parent)
    : QQuickWidget(parent), control(new ExplainerController(this))
{
    setResizeMode(QQuickWidget::SizeRootObjectToView);
    setClearColor(Qt::black);
    setMinimumSize(320, 240);
    setFocusPolicy(Qt::StrongFocus);
    // Qt 6.8's QQuickWidget cannot load from a module with initial properties by itself, so
    // the root item is created here and handed over (the widget then owns both).
    auto* component = new QQmlComponent(engine(), "MiniCompiler.Explainer", "Scene", this);
    QObject* root = component->isReady()
        ? component->createWithInitialProperties({{"controller", QVariant::fromValue(control)}})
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

void Explainer3DView::setIdleDrift(bool enabled)
{
    if (rootObject())
        rootObject()->setProperty("idleDrift", enabled);
}

void Explainer3DView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        emit escapePressed();
        return;
    }
    QQuickWidget::keyPressEvent(event);
}
