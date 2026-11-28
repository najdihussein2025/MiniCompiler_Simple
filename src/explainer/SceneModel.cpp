// SceneModel.cpp
#include "SceneModel.h"

#include <algorithm>

namespace {

bool isEpsilon(const Transition& t)
{
    return t.symbol == EPSILON;
}

}   // namespace

// ---- states ----------------------------------------------------------------------------

int SceneNodeModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(nodes.size());
}

QVariant SceneNodeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(nodes.size()))
        return {};
    const SceneNode& node = nodes[index.row()];
    const NodeEffects& fx = effects[index.row()];
    switch (role) {
    case StateIdRole: return node.stateId;
    case LabelRole: return node.label;
    case NoteRole: return node.note;
    case LongLabelRole: return node.longLabel;
    case CenterRole: return node.center;
    case AcceptingRole: return node.accepting;
    case StartRole: return node.start;
    case ToneRole: return fx.tone;
    case ToneDelayRole: return fx.toneDelay;
    case ToneSerialRole: return fx.toneSerial;
    case FlashToneRole: return fx.flashTone;
    case FlashDelayRole: return fx.flashDelay;
    case FlashSerialRole: return fx.flashSerial;
    case AppearDelayRole: return fx.appearDelay;
    case AppearSerialRole: return fx.appearSerial;
    case GroupRole: return fx.group;
    case OffsetRole: return fx.offset;
    case SnapFromRole: return fx.snapFrom;
    case SnapDurationRole: return fx.snapDuration;
    case SnapSerialRole: return fx.snapSerial;
    default: return {};
    }
}

QHash<int, QByteArray> SceneNodeModel::roleNames() const
{
    return {{StateIdRole, "stateId"},       {LabelRole, "label"},
            {NoteRole, "note"},             {LongLabelRole, "longLabel"},
            {CenterRole, "center"},         {AcceptingRole, "accepting"},
            {StartRole, "isStart"},         {ToneRole, "tone"},
            {ToneDelayRole, "toneDelay"},   {ToneSerialRole, "toneSerial"},
            {FlashToneRole, "flashTone"},   {FlashDelayRole, "flashDelay"},
            {FlashSerialRole, "flashSerial"}, {AppearDelayRole, "appearDelay"},
            {AppearSerialRole, "appearSerial"}, {GroupRole, "group"},
            {OffsetRole, "offset"},           {SnapFromRole, "snapFrom"},
            {SnapDurationRole, "snapDuration"}, {SnapSerialRole, "snapSerial"}};
}

void SceneNodeModel::changed(int row, const QList<int>& roles)
{
    const QModelIndex at = index(row);
    emit dataChanged(at, at, roles);
}

// ---- arrows ----------------------------------------------------------------------------

int SceneEdgeModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(edges.size());
}

QVariant SceneEdgeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(edges.size()))
        return {};
    const SceneEdge& edge = edges[index.row()];
    const EdgeEffects& fx = effects[index.row()];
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
    case ToneRole: return fx.tone;
    case ToneDelayRole: return fx.toneDelay;
    case SpreadRole: return fx.spread;
    case ToneSerialRole: return fx.toneSerial;
    case DrawDelayRole: return fx.drawDelay;
    case DrawSerialRole: return fx.drawSerial;
    default: return {};
    }
}

QHash<int, QByteArray> SceneEdgeModel::roleNames() const
{
    return {{FromRole, "fromId"},     {ToRole, "toId"},          {LabelRole, "label"},
            {EpsilonRole, "epsilon"}, {SelfLoopRole, "selfLoop"}, {P0Role, "p0"},
            {P1Role, "p1"},           {P2Role, "p2"},             {P3Role, "p3"},
            {LabelPositionRole, "labelPosition"}, {ToneRole, "tone"},
            {ToneDelayRole, "toneDelay"}, {SpreadRole, "spread"},
            {ToneSerialRole, "toneSerial"}, {DrawDelayRole, "drawDelay"},
            {DrawSerialRole, "drawSerial"}};
}

void SceneEdgeModel::changed(int row, const QList<int>& roles)
{
    const QModelIndex at = index(row);
    emit dataChanged(at, at, roles);
}

// ---- the layer ---------------------------------------------------------------------------

SceneModel::SceneModel(QObject* parent) : QObject(parent) {}

bool SceneModel::sameStates(const Automaton& automaton) const
{
    if (labels.empty() || automaton.states.empty())
        return false;
    const size_t common = std::min(labels.size(), automaton.states.size());
    for (size_t i = 0; i < common; ++i) {
        if (automaton.states[i].label != labels[i])
            return false;
    }
    return true;
}

void SceneModel::showAutomaton(const Automaton& automaton)
{
    const bool morph = sameStates(automaton);
    layout = SceneLayout::compute(automaton);
    labels.clear();
    for (const State& state : automaton.states)
        labels.push_back(state.label);
    if (morph)
        updateInPlace();
    else
        replaceAll();
    emit layoutChanged();
}

void SceneModel::clear()
{
    layout = SceneLayout();
    labels.clear();
    replaceAll();
    emit layoutChanged();
}

void SceneModel::replaceAll()
{
    nodeModel.beginResetModel();
    nodeModel.nodes = layout.nodes;
    nodeModel.effects.assign(layout.nodes.size(), NodeEffects());
    nodeModel.endResetModel();

    edgeModel.beginResetModel();
    edgeModel.edges = layout.edges;
    edgeModel.effects.assign(layout.edges.size(), EdgeEffects());
    edgeModel.endResetModel();
}

// Rows whose state / arrow still exists get their new data (QML glides them there); missing
// ones are removed and new ones appended. Effects of kept rows are kept.
void SceneModel::updateInPlace()
{
    // States: row = state id.
    const int oldCount = int(nodeModel.nodes.size());
    const int newCount = int(layout.nodes.size());
    if (newCount < oldCount) {
        nodeModel.beginRemoveRows(QModelIndex(), newCount, oldCount - 1);
        nodeModel.nodes.resize(newCount);
        nodeModel.effects.resize(newCount);
        nodeModel.endRemoveRows();
    }
    for (int row = 0; row < std::min(oldCount, newCount); ++row)
        nodeModel.nodes[row] = layout.nodes[row];
    if (std::min(oldCount, newCount) > 0)
        emit nodeModel.dataChanged(nodeModel.index(0), nodeModel.index(std::min(oldCount, newCount) - 1));
    if (newCount > oldCount) {
        nodeModel.beginInsertRows(QModelIndex(), oldCount, newCount - 1);
        for (int row = oldCount; row < newCount; ++row) {
            nodeModel.nodes.push_back(layout.nodes[row]);
            nodeModel.effects.push_back(NodeEffects());
        }
        nodeModel.endInsertRows();
    }

    // Arrows: matched by (from, to, ε).
    std::map<EdgeKey, size_t> wanted;
    for (size_t i = 0; i < layout.edges.size(); ++i) {
        const SceneEdge& e = layout.edges[i];
        wanted[{e.from, e.to, e.epsilon}] = i;
    }
    for (int row = int(edgeModel.edges.size()) - 1; row >= 0; --row) {
        const SceneEdge& e = edgeModel.edges[row];
        if (wanted.count({e.from, e.to, e.epsilon}) == 0) {
            edgeModel.beginRemoveRows(QModelIndex(), row, row);
            edgeModel.edges.erase(edgeModel.edges.begin() + row);
            edgeModel.effects.erase(edgeModel.effects.begin() + row);
            edgeModel.endRemoveRows();
        }
    }
    for (size_t row = 0; row < edgeModel.edges.size(); ++row) {
        const SceneEdge& e = edgeModel.edges[row];
        const EdgeKey key{e.from, e.to, e.epsilon};
        edgeModel.edges[row] = layout.edges[wanted[key]];
        wanted.erase(key);
    }
    if (!edgeModel.edges.empty())
        emit edgeModel.dataChanged(edgeModel.index(0), edgeModel.index(int(edgeModel.edges.size()) - 1));
    if (!wanted.empty()) {
        std::vector<size_t> added;
        for (const auto& entry : wanted)
            added.push_back(entry.second);
        std::sort(added.begin(), added.end());   // keep the layout's (deterministic) order
        const int first = int(edgeModel.edges.size());
        edgeModel.beginInsertRows(QModelIndex(), first, first + int(added.size()) - 1);
        for (size_t i : added) {
            edgeModel.edges.push_back(layout.edges[i]);
            edgeModel.effects.push_back(EdgeEffects());
        }
        edgeModel.endInsertRows();
    }
}

void SceneModel::setOrigin(const QVector3D& origin)
{
    if (origin == layerOrigin)
        return;
    layerOrigin = origin;
    emit layoutChanged();
}

void SceneModel::setDimmed(bool on)
{
    if (on == dimmed)
        return;
    dimmed = on;
    emit layoutChanged();
}

void SceneModel::setAnimate(bool on)
{
    if (on == animating)
        return;
    animating = on;
    emit animateChanged();
}

void SceneModel::clearEffects()
{
    for (NodeEffects& fx : nodeModel.effects) {
        const int toneSerial = fx.toneSerial + (fx.tone != Tone::Idle ? 1 : 0);
        fx = NodeEffects{Tone::Idle, 0, toneSerial, Tone::Idle, 0, fx.flashSerial, 0,
                         fx.appearSerial, -1, QVector3D(), QVector3D(), 0, fx.snapSerial};
    }
    if (!nodeModel.effects.empty())
        emit nodeModel.dataChanged(nodeModel.index(0), nodeModel.index(int(nodeModel.effects.size()) - 1));
    for (EdgeEffects& fx : edgeModel.effects) {
        const int toneSerial = fx.toneSerial + (fx.tone != Tone::Idle ? 1 : 0);
        fx = EdgeEffects{Tone::Idle, 0, false, toneSerial, 0, fx.drawSerial};
    }
    if (!edgeModel.effects.empty())
        emit edgeModel.dataChanged(edgeModel.index(0), edgeModel.index(int(edgeModel.effects.size()) - 1));
}

void SceneModel::setTone(int stateId, int tone, int delayMs)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    NodeEffects& fx = nodeModel.effects[stateId];
    fx.tone = tone;
    fx.toneDelay = delayMs;
    ++fx.toneSerial;
    nodeModel.changed(stateId, {SceneNodeModel::ToneRole, SceneNodeModel::ToneDelayRole,
                                SceneNodeModel::ToneSerialRole});
}

void SceneModel::flash(int stateId, int tone, int delayMs)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    NodeEffects& fx = nodeModel.effects[stateId];
    fx.flashTone = tone;
    fx.flashDelay = delayMs;
    ++fx.flashSerial;
    nodeModel.changed(stateId, {SceneNodeModel::FlashToneRole, SceneNodeModel::FlashDelayRole,
                                SceneNodeModel::FlashSerialRole});
}

void SceneModel::appear(int stateId, int delayMs)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    NodeEffects& fx = nodeModel.effects[stateId];
    fx.appearDelay = delayMs;
    ++fx.appearSerial;
    nodeModel.changed(stateId, {SceneNodeModel::AppearDelayRole, SceneNodeModel::AppearSerialRole});
}

void SceneModel::setGroup(int stateId, int group)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    nodeModel.effects[stateId].group = group;
    nodeModel.changed(stateId, {SceneNodeModel::GroupRole});
}

void SceneModel::setOffset(int stateId, const QVector3D& offset)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    nodeModel.effects[stateId].offset = offset;
    nodeModel.changed(stateId, {SceneNodeModel::OffsetRole});
}

void SceneModel::snap(int stateId, const QVector3D& from, int durationMs)
{
    if (stateId < 0 || stateId >= int(nodeModel.effects.size()))
        return;
    NodeEffects& fx = nodeModel.effects[stateId];
    fx.snapFrom = from;
    fx.snapDuration = durationMs;
    ++fx.snapSerial;
    nodeModel.changed(stateId, {SceneNodeModel::SnapFromRole, SceneNodeModel::SnapDurationRole,
                                SceneNodeModel::SnapSerialRole});
}

int SceneModel::edgeRow(const Transition& transition) const
{
    for (size_t row = 0; row < edgeModel.edges.size(); ++row) {
        const SceneEdge& e = edgeModel.edges[row];
        if (e.from == transition.from && e.to == transition.to && e.epsilon == isEpsilon(transition))
            return int(row);
    }
    return -1;
}

void SceneModel::setEdgeTone(const Transition& transition, int tone, int delayMs, bool spread)
{
    const int row = edgeRow(transition);
    if (row < 0)
        return;
    EdgeEffects& fx = edgeModel.effects[row];
    fx.tone = tone;
    fx.toneDelay = delayMs;
    fx.spread = spread;
    ++fx.toneSerial;
    edgeModel.changed(row, {SceneEdgeModel::ToneRole, SceneEdgeModel::ToneDelayRole,
                            SceneEdgeModel::SpreadRole, SceneEdgeModel::ToneSerialRole});
}

void SceneModel::drawEdge(const Transition& transition, int delayMs)
{
    const int row = edgeRow(transition);
    if (row < 0)
        return;
    EdgeEffects& fx = edgeModel.effects[row];
    fx.drawDelay = delayMs;
    ++fx.drawSerial;
    edgeModel.changed(row, {SceneEdgeModel::DrawDelayRole, SceneEdgeModel::DrawSerialRole});
}

QVector3D SceneModel::nodePosition(int stateId) const
{
    if (stateId < 0 || stateId >= int(layout.nodes.size()))
        return layerOrigin;
    return layout.nodes[stateId].center + layerOrigin;
}

bool SceneModel::edgeCurve(const Transition& transition, QVector3D& p0, QVector3D& p1, QVector3D& p2,
                           QVector3D& p3) const
{
    for (const SceneEdge& e : layout.edges) {
        if (e.from == transition.from && e.to == transition.to && e.epsilon == isEpsilon(transition)) {
            p0 = e.p0 + layerOrigin;
            p1 = e.p1 + layerOrigin;
            p2 = e.p2 + layerOrigin;
            p3 = e.p3 + layerOrigin;
            return true;
        }
    }
    return false;
}
