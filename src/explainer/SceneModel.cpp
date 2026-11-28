// SceneModel.cpp
#include "SceneModel.h"

int SceneNodeModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(nodes.size());
}

QVariant SceneNodeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(nodes.size()))
        return {};
    const SceneNode& node = nodes[index.row()];
    switch (role) {
    case StateIdRole: return node.stateId;
    case LabelRole: return node.label;
    case NoteRole: return node.note;
    case LongLabelRole: return node.longLabel;
    case CenterRole: return node.center;
    case AcceptingRole: return node.accepting;
    case StartRole: return node.start;
    case HighlightedRole: return bool(highlightedFlags[index.row()]);
    default: return {};
    }
}

QHash<int, QByteArray> SceneNodeModel::roleNames() const
{
    return {{StateIdRole, "stateId"},     {LabelRole, "label"},   {NoteRole, "note"}, {LongLabelRole, "longLabel"},
            {CenterRole, "center"},       {AcceptingRole, "accepting"},
            {StartRole, "isStart"},       {HighlightedRole, "highlighted"}};
}

void SceneNodeModel::reset(const std::vector<SceneNode>& list, const std::set<int>& highlighted)
{
    beginResetModel();
    nodes = list;
    highlightedFlags.assign(nodes.size(), false);
    for (int id : highlighted) {
        if (id >= 0 && id < int(nodes.size()))
            highlightedFlags[id] = true;
    }
    endResetModel();
}

void SceneNodeModel::setHighlighted(const std::set<int>& highlighted)
{
    for (int row = 0; row < int(nodes.size()); ++row) {
        const bool on = highlighted.count(nodes[row].stateId) > 0;
        if (highlightedFlags[row] != on) {
            highlightedFlags[row] = on;
            const QModelIndex changed = index(row);
            emit dataChanged(changed, changed, {HighlightedRole});
        }
    }
}

int SceneEdgeModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(edges.size());
}

QVariant SceneEdgeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(edges.size()))
        return {};
    const SceneEdge& edge = edges[index.row()];
    switch (role) {
    case FromRole: return edge.from;
    case ToRole: return edge.to;
    case LabelRole: return edge.label;
    case EpsilonRole: return edge.epsilon;
    case SelfLoopRole: return edge.selfLoop;
    case P0Role: return edge.p0;
    case P1Role: return edge.p1;
    case P2Role: return edge.p2;
    case P3Role: return edge.p3;
    case LabelPositionRole: return edge.labelPosition;
    default: return {};
    }
}

QHash<int, QByteArray> SceneEdgeModel::roleNames() const
{
    return {{FromRole, "fromId"}, {ToRole, "toId"},  {LabelRole, "label"},
            {EpsilonRole, "epsilon"}, {SelfLoopRole, "selfLoop"},
            {P0Role, "p0"}, {P1Role, "p1"}, {P2Role, "p2"}, {P3Role, "p3"},
            {LabelPositionRole, "labelPosition"}};
}

void SceneEdgeModel::reset(const std::vector<SceneEdge>& list)
{
    beginResetModel();
    edges = list;
    endResetModel();
}

SceneModel::SceneModel(QObject* parent) : QObject(parent) {}

void SceneModel::showAutomaton(const Automaton& automaton, const std::set<int>& highlighted)
{
    layout = SceneLayout::compute(automaton);
    text.clear();
    nodeModel.reset(layout.nodes, highlighted);
    edgeModel.reset(layout.edges);
    emit layoutChanged();
}

void SceneModel::highlightStates(const std::set<int>& stateIds)
{
    nodeModel.setHighlighted(stateIds);
}

void SceneModel::showMessage(const QString& message)
{
    layout = SceneLayout();
    text = message;
    nodeModel.reset({}, {});
    edgeModel.reset({});
    emit layoutChanged();
}
