// SceneModel.h
// The automaton the 3D scene shows, as data QML can bind to: one list model of states and one
// of arrows (both filled from SceneLayout), the start arrow and the size of the picture.
// QML only draws what is here; it never computes anything about the automaton itself.
#pragma once

#include "SceneLayout.h"

#include <QAbstractListModel>
#include <QObject>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <set>
#include <vector>

class SceneNodeModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { StateIdRole = Qt::UserRole + 1, LabelRole, NoteRole, LongLabelRole, CenterRole,
                AcceptingRole, StartRole, HighlightedRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reset(const std::vector<SceneNode>& nodes, const std::set<int>& highlighted);
    void setHighlighted(const std::set<int>& highlighted);

private:
    std::vector<SceneNode> nodes;
    std::vector<bool> highlightedFlags;
};

class SceneEdgeModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { FromRole = Qt::UserRole + 1, ToRole, LabelRole, EpsilonRole, SelfLoopRole,
                P0Role, P1Role, P2Role, P3Role, LabelPositionRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reset(const std::vector<SceneEdge>& edges);

private:
    std::vector<SceneEdge> edges;
};

class SceneModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++ by Explainer3DView")
    Q_PROPERTY(SceneNodeModel* nodes READ nodes CONSTANT)
    Q_PROPERTY(SceneEdgeModel* edges READ edges CONSTANT)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY layoutChanged)
    Q_PROPERTY(QString message READ message NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D center READ center NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D extent READ extent NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D startFrom READ startFrom NOTIFY layoutChanged)
    Q_PROPERTY(QVector3D startTo READ startTo NOTIFY layoutChanged)
    Q_PROPERTY(float stateRadius READ stateRadius CONSTANT)
    Q_PROPERTY(float ringRadius READ ringRadius CONSTANT)
public:
    explicit SceneModel(QObject* parent = nullptr);

    void showAutomaton(const Automaton& automaton, const std::set<int>& highlighted = {});
    void highlightStates(const std::set<int>& stateIds);
    void showMessage(const QString& text);   // an empty scene with a sentence

    SceneNodeModel* nodes() { return &nodeModel; }
    SceneEdgeModel* edges() { return &edgeModel; }
    bool isEmpty() const { return layout.nodes.empty(); }
    QString message() const { return text; }
    QVector3D center() const { return (layout.boundsMin + layout.boundsMax) / 2; }
    QVector3D extent() const { return layout.boundsMax - layout.boundsMin; }
    QVector3D startFrom() const { return layout.startFrom; }
    QVector3D startTo() const { return layout.startTo; }
    static float stateRadius() { return SceneLayout::STATE_RADIUS; }
    static float ringRadius() { return SceneLayout::RING_RADIUS; }

signals:
    void layoutChanged();

private:
    SceneLayout layout;
    SceneNodeModel nodeModel;
    SceneEdgeModel edgeModel;
    QString text;
};
