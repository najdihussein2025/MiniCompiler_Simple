// Effects.h
// Short-lived things of the animations, as list models QML instantiates once per step:
//   ParticleModel — glowing particles that travel along a curve (move(T, a) along a-arrows,
//                   the ε-closure condensing into a DFA state);
//   BoxModel      — translucent boxes around sub-machines that snap together (Thompson).
// Each row carries its own delay and duration; QML runs the motion and removes nothing:
// the next step replaces the whole list.
#pragma once

#include <QAbstractListModel>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <vector>

struct Particle {
    QVector3D p0, p1, p2, p3;   // the path, a cubic Bézier curve in scene coordinates
    int delay = 0;              // ms (already divided by the playback speed)
    int duration = 800;
    int tone = 0;               // see Tone in SceneModel.h
};

struct SnapBox {
    QVector3D center;
    QVector3D size;
    QVector3D from;             // the box starts this far from `center` and snaps in
    int delay = 0;
    int duration = 700;
};

class ParticleModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { P0Role = Qt::UserRole + 1, P1Role, P2Role, P3Role, DelayRole, DurationRole, ToneRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void launch(std::vector<Particle> particles);   // replaces the current ones
    void clear() { launch({}); }

private:
    std::vector<Particle> particles;
};

class BoxModel : public QAbstractListModel {
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { CenterRole = Qt::UserRole + 1, SizeRole, FromRole, DelayRole, DurationRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void show(std::vector<SnapBox> boxes);
    void clear() { show({}); }

private:
    std::vector<SnapBox> boxes;
};
