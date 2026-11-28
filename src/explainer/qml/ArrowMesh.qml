// ArrowMesh.qml
// One arrow drawn by the shared template mesh and the edge shaders: a tube along the cubic
// curve p0..p3 ending in a cone at p3. progress draws it in; the glow (colour, strength,
// progress) is light covering the arrow up to glowProgress.
import QtQuick
import QtQuick3D

Model {
    id: arrow

    required property Geometry edgeMesh
    property vector3d p0
    property vector3d p1
    property vector3d p2
    property vector3d p3
    property real radius: 1.6
    property real arrowLength: 13
    property real arrowRadius: 5
    property bool dashed: false
    property real progress: 1
    property color baseColor: "#a6bbe6"
    property color emissive: Qt.rgba(0.15, 0.21, 0.36, 1)
    property color glowColor: "#33e1ff"
    property real glowStrength: 0
    property real glowProgress: 1

    geometry: edgeMesh
    materials: CustomMaterial {
        shadingMode: CustomMaterial.Shaded
        cullMode: Material.NoCulling
        vertexShader: "edge.vert"
        fragmentShader: "edge.frag"
        property vector3d uP0: arrow.p0
        property vector3d uP1: arrow.p1
        property vector3d uP2: arrow.p2
        property vector3d uP3: arrow.p3
        property real uRadius: arrow.radius
        property real uArrowLength: arrow.arrowLength
        property real uArrowRadius: arrow.arrowRadius
        property real uDashed: arrow.dashed ? 1.0 : 0.0
        property real uProgress: arrow.progress
        property color uBaseColor: arrow.baseColor
        property color uEmissive: arrow.emissive
        property color uGlowColor: arrow.glowColor
        property real uGlowStrength: arrow.glowStrength
        property real uGlowProgress: arrow.glowProgress
    }
}
