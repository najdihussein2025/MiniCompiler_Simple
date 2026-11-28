// Meshes.cpp
#include "Meshes.h"

#include <QByteArray>
#include <QtMath>
#include <cmath>

namespace {

const int TUBE_RINGS = 64;     // rings along the curve
const int TUBE_SIDES = 10;     // vertices around the tube
const int CONE_SIDES = 16;
const int VERTEX_FLOATS = 6;   // position xyz + normal xyz

void appendVertex(QByteArray& data, float x, float y, float z)
{
    // The normal is computed by the shader; a placeholder keeps the attribute layout complete.
    const float values[VERTEX_FLOATS] = {x, y, z, 0.0f, 0.0f, 1.0f};
    data.append(reinterpret_cast<const char*>(values), sizeof(values));
}

void appendTriangle(QByteArray& data, quint32 a, quint32 b, quint32 c)
{
    const quint32 values[3] = {a, b, c};
    data.append(reinterpret_cast<const char*>(values), sizeof(values));
}

void describeLayout(QQuick3DGeometry& geometry)
{
    geometry.setStride(VERTEX_FLOATS * int(sizeof(float)));
    geometry.setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    geometry.addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0,
                          QQuick3DGeometry::Attribute::F32Type);
    geometry.addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 3 * int(sizeof(float)),
                          QQuick3DGeometry::Attribute::F32Type);
    geometry.addAttribute(QQuick3DGeometry::Attribute::IndexSemantic, 0,
                          QQuick3DGeometry::Attribute::U32Type);
}

}   // namespace

// Vertex = (t along the curve 0..1, angle around the axis, part). The real shape is made by
// the shader from the arrow's control points, so the mesh is the same for every arrow.
EdgeMeshGeometry::EdgeMeshGeometry(QQuick3DObject* parent) : QQuick3DGeometry(parent)
{
    QByteArray vertices;
    QByteArray indices;
    const float twoPi = 2.0f * float(M_PI);
    for (int r = 0; r <= TUBE_RINGS; ++r) {
        for (int s = 0; s < TUBE_SIDES; ++s)
            appendVertex(vertices, float(r) / TUBE_RINGS, twoPi * float(s) / TUBE_SIDES, Tube);
    }
    for (int r = 0; r < TUBE_RINGS; ++r) {
        for (int s = 0; s < TUBE_SIDES; ++s) {
            const quint32 a = quint32(r * TUBE_SIDES + s);
            const quint32 b = quint32(r * TUBE_SIDES + (s + 1) % TUBE_SIDES);
            appendTriangle(indices, a, a + TUBE_SIDES, b);
            appendTriangle(indices, b, a + TUBE_SIDES, b + TUBE_SIDES);
        }
    }
    const quint32 first = quint32((TUBE_RINGS + 1) * TUBE_SIDES);
    for (int s = 0; s < CONE_SIDES; ++s) {
        const float angle = twoPi * float(s) / CONE_SIDES;
        appendVertex(vertices, 1.0f, angle, ConeSide);
        appendVertex(vertices, 1.0f, angle, ConeTip);
        appendVertex(vertices, 1.0f, angle, ConeBase);
    }
    const quint32 baseCentre = first + CONE_SIDES * 3;
    appendVertex(vertices, 1.0f, 0.0f, ConeBaseCentre);
    for (int s = 0; s < CONE_SIDES; ++s) {
        const quint32 ring = first + quint32(s * 3);
        const quint32 next = first + quint32(((s + 1) % CONE_SIDES) * 3);
        appendTriangle(indices, ring, next, ring + 1);
        appendTriangle(indices, baseCentre, next + 2, ring + 2);
    }

    describeLayout(*this);
    setVertexData(vertices);
    setIndexData(indices);
    // The shader moves the vertices anywhere in the scene: never cull an arrow.
    setBounds(QVector3D(-1e6f, -1e6f, -1e6f), QVector3D(1e6f, 1e6f, 1e6f));
}

TorusGeometry::TorusGeometry(QQuick3DObject* parent) : QQuick3DGeometry(parent)
{
    rebuild();
}

void TorusGeometry::setMajorRadius(float value)
{
    if (qFuzzyCompare(m_major, value))
        return;
    m_major = value;
    rebuild();
    emit shapeChanged();
}

void TorusGeometry::setMinorRadius(float value)
{
    if (qFuzzyCompare(m_minor, value))
        return;
    m_minor = value;
    rebuild();
    emit shapeChanged();
}

// A ring lying in the x-y plane, centred on the origin.
void TorusGeometry::rebuild()
{
    const int rings = 64;
    const int sides = 12;
    QByteArray vertices;
    QByteArray indices;
    vertices.reserve(rings * sides * VERTEX_FLOATS * 4);
    indices.reserve(rings * sides * 6 * 4);
    for (int r = 0; r < rings; ++r) {
        const float a = 2.0f * float(M_PI) * float(r) / rings;
        const QVector3D centreDir(std::cos(a), std::sin(a), 0);
        for (int s = 0; s < sides; ++s) {
            const float b = 2.0f * float(M_PI) * float(s) / sides;
            const QVector3D normal = centreDir * std::cos(b) + QVector3D(0, 0, std::sin(b));
            const QVector3D position = centreDir * m_major + normal * m_minor;
            const float values[VERTEX_FLOATS] = {position.x(), position.y(), position.z(),
                                                 normal.x(),   normal.y(),   normal.z()};
            vertices.append(reinterpret_cast<const char*>(values), sizeof(values));
        }
    }
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < sides; ++s) {
            const quint32 a = quint32(r * sides + s);
            const quint32 b = quint32(r * sides + (s + 1) % sides);
            const quint32 c = quint32(((r + 1) % rings) * sides + s);
            const quint32 d = quint32(((r + 1) % rings) * sides + (s + 1) % sides);
            appendTriangle(indices, a, c, b);
            appendTriangle(indices, b, c, d);
        }
    }
    clear();
    describeLayout(*this);
    setVertexData(vertices);
    setIndexData(indices);
    const float extent = m_major + m_minor;
    setBounds(QVector3D(-extent, -extent, -m_minor), QVector3D(extent, extent, m_minor));
    update();
}

QVector3D BezierFollower::position() const
{
    const float t = float(m_t);
    const float u = 1 - t;
    return m_p0 * (u * u * u) + m_p1 * (3 * u * u * t) + m_p2 * (3 * u * t * t) + m_p3 * (t * t * t);
}
