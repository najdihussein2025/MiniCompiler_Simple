// Meshes.h
// Meshes of the 3D explainer that Qt Quick 3D does not have built in, plus a small helper.
//   EdgeMeshGeometry — ONE template mesh shared by every arrow. Each vertex only stores where it
//                      sits on the arrow (curve parameter, angle around the tube, part); the
//                      vertex shader edge.vert bends it along the arrow's Bézier curve. So arrows
//                      can move, draw in, dash and glow without any mesh being rebuilt.
//   TorusGeometry    — the ring of an accepting state.
//   BezierFollower   — a point travelling along a cubic Bézier curve (particles, test-word token).
// Meshes are built once (or when a property changes), never per frame.
#pragma once

#include <QObject>
#include <QQuick3DGeometry>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>

class EdgeMeshGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
public:
    explicit EdgeMeshGeometry(QQuick3DObject* parent = nullptr);

    // Vertex position.z = part of the arrow (see edge.vert).
    enum Part { Tube = 0, ConeSide = 1, ConeTip = 2, ConeBase = 3, ConeBaseCentre = 4 };
};

class TorusGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(float majorRadius READ majorRadius WRITE setMajorRadius NOTIFY shapeChanged)
    Q_PROPERTY(float minorRadius READ minorRadius WRITE setMinorRadius NOTIFY shapeChanged)
public:
    explicit TorusGeometry(QQuick3DObject* parent = nullptr);

    float majorRadius() const { return m_major; }
    float minorRadius() const { return m_minor; }
    void setMajorRadius(float value);
    void setMinorRadius(float value);

signals:
    void shapeChanged();

private:
    void rebuild();

    float m_major = 33.0f;
    float m_minor = 1.4f;
};

// position = point of the curve p0..p3 at t. Animating t moves the point without allocating.
class BezierFollower : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVector3D p0 MEMBER m_p0 NOTIFY curveChanged)
    Q_PROPERTY(QVector3D p1 MEMBER m_p1 NOTIFY curveChanged)
    Q_PROPERTY(QVector3D p2 MEMBER m_p2 NOTIFY curveChanged)
    Q_PROPERTY(QVector3D p3 MEMBER m_p3 NOTIFY curveChanged)
    Q_PROPERTY(qreal t MEMBER m_t NOTIFY curveChanged)
    Q_PROPERTY(QVector3D position READ position NOTIFY curveChanged)
public:
    using QObject::QObject;
    QVector3D position() const;

signals:
    void curveChanged();

private:
    QVector3D m_p0, m_p1, m_p2, m_p3;
    qreal m_t = 0;
};
