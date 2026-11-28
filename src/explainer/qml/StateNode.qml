// StateNode.qml
// One state: a glossy sphere with a soft glow, its label written on it, the NFA set of a DFA
// state underneath, and a translucent outer ring when it is accepting.
import QtQuick
import QtQuick3D
import MiniCompiler.Explainer

Node {
    id: node

    // From SceneModel.nodes (one row per state).
    required property int stateId
    required property string label
    required property string note
    required property bool longLabel     // too long for the sphere: written under it
    required property vector3d center
    required property bool accepting
    required property bool isStart
    required property bool highlighted

    required property Node viewCamera
    required property Texture haloTexture   // one white radial gradient shared by all states
    property real radius: 24
    property real ringRadius: 33

    readonly property color idleColor: "#8fb0ee"
    readonly property color activeColor: "#33e1ff"
    readonly property color tint: highlighted ? activeColor : idleColor

    position: center

    Model {
        source: "#Sphere"
        scale: Qt.vector3d(node.radius / 50, node.radius / 50, node.radius / 50)
        materials: PrincipledMaterial {
            baseColor: Qt.darker(node.tint, 2.4)
            metalness: 0.0
            roughness: 0.12
            clearcoatAmount: 1.0
            clearcoatRoughnessAmount: 0.03
            emissiveFactor: node.highlighted ? Qt.vector3d(0.08, 0.62, 0.80)
                                             : Qt.vector3d(0.07, 0.11, 0.22)
        }
    }

    // The accepting ring turns with the camera, so it always reads as a ring.
    Model {
        visible: node.accepting
        rotation: node.viewCamera ? node.viewCamera.sceneRotation : Qt.quaternion(1, 0, 0, 0)
        geometry: TorusGeometry { majorRadius: node.ringRadius; minorRadius: 1.5 }
        materials: PrincipledMaterial {
            baseColor: "#d6e6ff"
            emissiveFactor: Qt.vector3d(0.25, 0.32, 0.45)
            opacity: 0.55
            alphaMode: PrincipledMaterial.Blend
            roughness: 0.3
            cullMode: Material.NoCulling
        }
    }

    Billboard {
        viewCamera: node.viewCamera

        // Soft glow around the sphere: a camera-facing quad with a radial gradient, blended
        // (blended objects do not write depth, so it never hides an arrow behind it).
        Model {
            source: "#Rectangle"
            readonly property real size: node.radius * 4.4
            scale: Qt.vector3d(size / 100, size / 100, 1)
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColorMap: node.haloTexture
                baseColor: Qt.rgba(node.tint.r, node.tint.g, node.tint.b, node.highlighted ? 0.75 : 0.3)
                alphaMode: PrincipledMaterial.Blend
                blendMode: PrincipledMaterial.Screen
            }
        }

        // A short label ("q3", "D2") is written on the front of the sphere; a long one (a
        // merged state "{D0,D2,D3}") would not fit, so it goes under the sphere on a pill.
        // Text is drawn at twice the size and scaled down: crisper.
        Node {
            visible: !node.longLabel
            z: node.radius + 1
            scale: Qt.vector3d(0.5, 0.5, 0.5)
            Text {
                x: -width / 2
                y: -height / 2
                text: node.label
                color: "white"
                font.family: "Segoe UI"
                font.pixelSize: node.label.length > 3 ? 26 : 34
                font.bold: true
                style: Text.Outline
                styleColor: "#a0000000"
            }
        }
        Node {
            visible: node.longLabel
            y: -(node.radius + 17)
            z: 8
            scale: Qt.vector3d(0.5, 0.5, 0.5)
            Rectangle {
                x: -width / 2
                y: -height / 2
                width: longText.implicitWidth + 18
                height: longText.implicitHeight + 4
                radius: height / 2
                color: "#d9060a13"
                Text {
                    id: longText
                    anchors.centerIn: parent
                    text: node.label
                    color: "white"
                    font.family: "Segoe UI"
                    font.pixelSize: 28
                    font.bold: true
                }
            }
        }

        // The NFA set of a DFA state, under the sphere (and under a long label), on a dark
        // pill so arrows behind it do not run through the text.
        Node {
            visible: node.note.length > 0
            y: -(node.radius + 17) - (node.longLabel ? 18 : 0)
            z: 8
            scale: Qt.vector3d(0.5, 0.5, 0.5)
            Rectangle {
                x: -width / 2
                y: -height / 2
                width: noteText.implicitWidth + 18
                height: noteText.implicitHeight + 4
                radius: height / 2
                color: "#d9060a13"
                Text {
                    id: noteText
                    anchors.centerIn: parent
                    text: node.note
                    color: node.highlighted ? "#9befff" : "#93a8cc"
                    font.family: "Consolas"
                    font.pixelSize: 26
                }
            }
        }
    }
}
