// Effects.cpp
#include "Effects.h"

int ParticleModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(particles.size());
}

QVariant ParticleModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(particles.size()))
        return {};
    const Particle& p = particles[index.row()];
    switch (role) {
    case P0Role: return p.p0;
    case P1Role: return p.p1;
    case P2Role: return p.p2;
    case P3Role: return p.p3;
    case DelayRole: return p.delay;
    case DurationRole: return p.duration;
    case ToneRole: return p.tone;
    default: return {};
    }
}

QHash<int, QByteArray> ParticleModel::roleNames() const
{
    return {{P0Role, "p0"}, {P1Role, "p1"}, {P2Role, "p2"}, {P3Role, "p3"},
            {DelayRole, "delay"}, {DurationRole, "duration"}, {ToneRole, "tone"}};
}

void ParticleModel::launch(std::vector<Particle> list)
{
    if (list.empty() && particles.empty())
        return;
    beginResetModel();
    particles = std::move(list);
    endResetModel();
}

int BoxModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : int(boxes.size());
}

QVariant BoxModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= int(boxes.size()))
        return {};
    const SnapBox& b = boxes[index.row()];
    switch (role) {
    case CenterRole: return b.center;
    case SizeRole: return b.size;
    case FromRole: return b.from;
    case DelayRole: return b.delay;
    case DurationRole: return b.duration;
    default: return {};
    }
}

QHash<int, QByteArray> BoxModel::roleNames() const
{
    return {{CenterRole, "center"}, {SizeRole, "boxSize"}, {FromRole, "from"},
            {DelayRole, "delay"}, {DurationRole, "duration"}};
}

void BoxModel::show(std::vector<SnapBox> list)
{
    if (list.empty() && boxes.empty())
        return;
    beginResetModel();
    boxes = std::move(list);
    endResetModel();
}
