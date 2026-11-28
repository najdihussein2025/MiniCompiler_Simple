// EdgeTube.qml
// One arrow: a curved tube ending in a cone, with its symbols on a floating label.
// ε-moves are thinner, dimmer and dashed.
import QtQuick
import QtQuick3D
import MiniCompiler.Explainer

Node {
    id: edge

    // From SceneModel.edges (one row per drawn arrow).
    required property int fromId
    required property int toId
    required property string label
    required property bool epsilon
    required property bool selfLoop
    required property vector3d p0
    required property vector3d p1
    required property vector3d p2
    required property vector3d p3
    required property vector3d labelPosition

    required property Node viewCamera

    Model {
        geometry: TubeGeometry {
            p0: edge.p0
            p1: edge.p1
            p2: edge.p2
            p3: edge.p3
            dashed: edge.epsilon
            radius: edge.epsilon ? 1.05 : 1.6
            arrowLength: edge.epsilon ? 11 : 13
            arrowRadius: edge.epsilon ? 4.0 : 5.0
        }
        // Opaque even for ε (dimmer colour instead of transparency): opaque objects are drawn
        // first, so labels and glows can never hide part of an arrow.
        materials: PrincipledMaterial {
            baseColor: edge.epsilon ? "#46557a" : "#a6bbe6"
            emissiveFactor: edge.epsilon ? Qt.vector3d(0.05, 0.07, 0.13) : Qt.vector3d(0.15, 0.21, 0.36)
            metalness: 0.1
            roughness: 0.35
            cullMode: Material.NoCulling
        }
    }

    Billboard {
        viewCamera: edge.viewCamera
        position: edge.labelPosition
        scale: Qt.vector3d(0.5, 0.5, 0.5)
        Rectangle {
            x: -width / 2
            y: -height / 2
            width: symbols.implicitWidth + 16
            height: symbols.implicitHeight + 4
            radius: height / 2
            color: edge.epsilon ? "#99080d18" : "#cc0a1222"
            border.color: edge.epsilon ? "#33475f88" : "#664f6ea8"
            border.width: 1
            Text {
                id: symbols
                anchors.centerIn: parent
                text: edge.label
                color: edge.epsilon ? "#7f93b8" : "#e3ecff"
                font.family: "Consolas"
                font.pixelSize: 30
            }
        }
    }
}
