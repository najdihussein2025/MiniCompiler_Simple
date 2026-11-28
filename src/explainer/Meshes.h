// TubeGeometry.h
// Meshes of the 3D explainer that Qt Quick 3D does not have built in:
//   TubeGeometry  — a round tube along a cubic Bézier curve, optionally dashed, ending in a
//                   cone arrowhead whose tip is exactly at p3;
//   TorusGeometry — a ring (the outer ring of an accepting state).
// The mesh is rebuilt only when a property changes, never per frame.
#pragma once

#include <QByteArray>
#include <QQuick3DGeometry>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>

class TubeGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVector3D p0 MEMBER m_p0 WRITE setP0 NOTIFY shapeChanged)
    Q_PROPERTY(QVector3D p1 MEMBER m_p1 WRITE setP1 NOTIFY shapeChanged)
    Q_PROPERTY(QVector3D p2 MEMBER m_p2 WRITE setP2 NOTIFY shapeChanged)
    Q_PROPERTY(QVector3D p3 MEMBER m_p3 WRITE setP3 NOTIFY shapeChanged)
    Q_PROPERTY(float radius MEMBER m_radius WRITE setRadius NOTIFY shapeChanged)
    Q_PROPERTY(bool dashed MEMBER m_dashed WRITE setDashed NOTIFY shapeChanged)
    Q_PROPERTY(float arrowLength MEMBER m_arrowLength WRITE setArrowLength NOTIFY shapeChanged)
    Q_PROPERTY(float arrowRadius MEMBER m_arrowRadius WRITE setArrowRadius NOTIFY shapeChanged)
public:
    explicit TubeGeometry(QQuick3DObject* parent = nullptr);

    void setP0(const QVector3D& value) { change(m_p0, value); }
    void setP1(const QVector3D& value) { change(m_p1, value); }
    void setP2(const QVector3D& value) { change(m_p2, value); }
    void setP3(const QVector3D& value) { change(m_p3, value); }
    void setRadius(float value) { change(m_radius, value); }
    void setDashed(bool value) { change(m_dashed, value); }
    void setArrowLength(float value) { change(m_arrowLength, value); }
    void setArrowRadius(float value) { change(m_arrowRadius, value); }

signals:
    void shapeChanged();

private:
    template <typename T>
    void change(T& member, const T& value)
    {
        if (member == value)
            return;
        member = value;
        scheduleRebuild();
        emit shapeChanged();
    }
    void scheduleRebuild();
    void rebuild();
    QVector3D point(float t) const;
    QVector3D tangent(float t) const;
    void addVertex(const QVector3D& position, const QVector3D& normal);
    void addTriangle(quint32 a, quint32 b, quint32 c);

    QVector3D m_p0, m_p1, m_p2, m_p3;
    float m_radius = 1.6f;
    bool m_dashed = false;
    float m_arrowLength = 13.0f;
    float m_arrowRadius = 5.0f;

    bool m_rebuildPending = false;
    QByteArray m_vertices;
    QByteArray m_indices;
    QVector3D m_min, m_max;
};

class TorusGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(float majorRadius MEMBER m_major WRITE setMajorRadius NOTIFY shapeChanged)
    Q_PROPERTY(float minorRadius MEMBER m_minor WRITE setMinorRadius NOTIFY shapeChanged)
public:
    explicit TorusGeometry(QQuick3DObject* parent = nullptr);

    void setMajorRadius(float value);
    void setMinorRadius(float value);

signals:
    void shapeChanged();

private:
    void rebuild();

    float m_major = 33.0f;
    float m_minor = 1.4f;
};
