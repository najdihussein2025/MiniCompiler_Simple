// TubeGeometry.cpp
#include "TubeGeometry.h"

#include <QMetaObject>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const int SIDES = 10;              // vertices around the tube
const int CONE_SIDES = 16;
const float DASH = 8.0f;           // ε-arrows: dash and gap lengths along the curve
const float GAP = 6.0f;
const int VERTEX_FLOATS = 6;       // position xyz + normal xyz

// Any unit vector perpendicular to `v`.
QVector3D perpendicular(const QVector3D& v)
{
    const QVector3D axis = std::abs(v.z()) < 0.9f ? QVector3D(0, 0, 1) : QVector3D(1, 0, 0);
    return QVector3D::crossProduct(v, axis).normalized();
}

}   // namespace

TubeGeometry::TubeGeometry(QQuick3DObject* parent) : QQuick3DGeometry(parent)
{
    scheduleRebuild();
}

// Several properties are usually set together (all four points); build once afterwards.
void TubeGeometry::scheduleRebuild()
{
    if (m_rebuildPending)
        return;
    m_rebuildPending = true;
    QMetaObject::invokeMethod(this, [this] { rebuild(); }, Qt::QueuedConnection);
}

QVector3D TubeGeometry::point(float t) const
{
    const float u = 1 - t;
    return m_p0 * (u * u * u) + m_p1 * (3 * u * u * t) + m_p2 * (3 * u * t * t) + m_p3 * (t * t * t);
}

QVector3D TubeGeometry::tangent(float t) const
{
    const float u = 1 - t;
    QVector3D d = (m_p1 - m_p0) * (3 * u * u) + (m_p2 - m_p1) * (6 * u * t) + (m_p3 - m_p2) * (3 * t * t);
    if (d.lengthSquared() < 1e-8f)
        d = m_p3 - m_p0;
    return d.lengthSquared() < 1e-8f ? QVector3D(1, 0, 0) : d.normalized();
}

void TubeGeometry::addVertex(const QVector3D& position, const QVector3D& normal)
{
    const float values[VERTEX_FLOATS] = {position.x(), position.y(), position.z(),
                                         normal.x(),   normal.y(),   normal.z()};
    m_vertices.append(reinterpret_cast<const char*>(values), sizeof(values));
    m_min = QVector3D(std::min(m_min.x(), position.x()), std::min(m_min.y(), position.y()),
                      std::min(m_min.z(), position.z()));
    m_max = QVector3D(std::max(m_max.x(), position.x()), std::max(m_max.y(), position.y()),
                      std::max(m_max.z(), position.z()));
}

void TubeGeometry::addTriangle(quint32 a, quint32 b, quint32 c)
{
    const quint32 values[3] = {a, b, c};
    m_indices.append(reinterpret_cast<const char*>(values), sizeof(values));
}

void TubeGeometry::rebuild()
{
    m_rebuildPending = false;
    m_vertices.clear();   // only when a property changed, never per frame;
    m_indices.clear();    // reserve() below gets the space back in one allocation
    m_min = QVector3D(1e9f, 1e9f, 1e9f);
    m_max = -m_min;

    // Where the tube ends and the arrowhead starts: the last point of the curve that is at
    // least one arrow length away from the tip.
    const int probe = 64;
    float baseT = 1.0f;
    for (int i = probe; i >= 0; --i) {
        const float t = float(i) / probe;
        if ((point(t) - m_p3).length() >= m_arrowLength) {
            baseT = t;
            break;
        }
        baseT = 0;
    }

    const float roughLength =(m_p1 - m_p0).length() + (m_p2 - m_p1).length() + (m_p3 - m_p2).length();
    const int samples = std::clamp(int(roughLength / 3.0f), 16, 220);
    m_vertices.reserve((samples + 1) * SIDES * VERTEX_FLOATS * 4 + (CONE_SIDES * 3 + 2) * VERTEX_FLOATS * 4);
    m_indices.reserve(samples * SIDES * 6 * 4 + CONE_SIDES * 6 * 4);

    // Tube: rings of SIDES vertices along the curve, oriented by parallel transport so the
    // tube does not twist.
    QVector3D previousPoint = point(0);
    QVector3D normal = perpendicular(tangent(0));
    float arcLength = 0;
    std::vector<float> ringArc;
    ringArc.reserve(samples + 1);
    for (int i = 0; i <= samples; ++i) {
        const float t = baseT * float(i) / samples;
        const QVector3D centre = point(t);
        const QVector3D along = tangent(t);
        arcLength += (centre - previousPoint).length();
        previousPoint = centre;
        ringArc.push_back(arcLength);
        normal = (normal - along * QVector3D::dotProduct(normal, along));
        normal = normal.lengthSquared() < 1e-8f ? perpendicular(along) : normal.normalized();
        const QVector3D binormal = QVector3D::crossProduct(along, normal);
        for (int s = 0; s < SIDES; ++s) {
            const float angle = 2.0f * float(M_PI) * float(s) / SIDES;
            const QVector3D out = normal * std::cos(angle) + binormal * std::sin(angle);
            addVertex(centre + out * m_radius, out);
        }
    }
    for (int i = 0; i < samples; ++i) {
        if (m_dashed) {
            const float middle = (ringArc[i] + ringArc[i + 1]) / 2;
            if (std::fmod(middle, DASH + GAP) > DASH)
                continue;
        }
        for (int s = 0; s < SIDES; ++s) {
            const quint32 a = quint32(i * SIDES + s);
            const quint32 b = quint32(i * SIDES + (s + 1) % SIDES);
            const quint32 c = a + SIDES;
            const quint32 d = b + SIDES;
            addTriangle(a, c, b);
            addTriangle(b, c, d);
        }
    }

    // Arrowhead: a cone from the end of the tube to p3.
    if (m_arrowLength > 0) {
        const QVector3D base = point(baseT);
        QVector3D axis = m_p3 - base;
        axis = axis.lengthSquared() < 1e-8f ? tangent(1) : axis.normalized();
        const QVector3D u = perpendicular(axis);
        const QVector3D v = QVector3D::crossProduct(axis, u);
        const float slope = m_arrowRadius / std::max(m_arrowLength, 0.001f);
        const quint32 first = quint32(m_vertices.size() / (VERTEX_FLOATS * 4));
        for (int s = 0; s < CONE_SIDES; ++s) {
            const float angle = 2.0f * float(M_PI) * float(s) / CONE_SIDES;
            const QVector3D out = u * std::cos(angle) + v * std::sin(angle);
            const QVector3D side = (out + axis * slope).normalized();
            addVertex(base + out * m_arrowRadius, side);   // side ring
            addVertex(m_p3, side);                          // tip, one per side for smooth shading
            addVertex(base + out * m_arrowRadius, -axis);   // base disc ring
        }
        const quint32 baseCentre = first + CONE_SIDES * 3;
        addVertex(base, -axis);
        for (int s = 0; s < CONE_SIDES; ++s) {
            const quint32 ring = first + quint32(s * 3);
            const quint32 nextRing = first + quint32(((s + 1) % CONE_SIDES) * 3);
            addTriangle(ring, nextRing, ring + 1);
            addTriangle(baseCentre, nextRing + 2, ring + 2);
        }
    }

    setStride(VERTEX_FLOATS * int(sizeof(float)));
    setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    clear();
    addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0,
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 3 * int(sizeof(float)),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::IndexSemantic, 0, QQuick3DGeometry::Attribute::U32Type);
    setVertexData(m_vertices);
    setIndexData(m_indices);
    setBounds(m_min, m_max);
    update();
}

TorusGeometry::TorusGeometry(QQuick3DObject* parent) : QQuick3DGeometry(parent)
{
    rebuild();
}

void TorusGeometry::setMajorRadius(float value)
{
    if (m_major == value)
        return;
    m_major = value;
    rebuild();
    emit shapeChanged();
}

void TorusGeometry::setMinorRadius(float value)
{
    if (m_minor == value)
        return;
    m_minor = value;
    rebuild();
    emit shapeChanged();
}

// A ring lying in the x-y plane (facing the default camera), centred on the origin.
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
            const quint32 values[6] = {a, c, b, b, c, d};
            indices.append(reinterpret_cast<const char*>(values), sizeof(values));
        }
    }
    setStride(VERTEX_FLOATS * int(sizeof(float)));
    setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    clear();
    addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0,
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 3 * int(sizeof(float)),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::IndexSemantic, 0, QQuick3DGeometry::Attribute::U32Type);
    setVertexData(vertices);
    setIndexData(indices);
    const float extent = m_major + m_minor;
    setBounds(QVector3D(-extent, -extent, -m_minor), QVector3D(extent, extent, m_minor));
    update();
}
