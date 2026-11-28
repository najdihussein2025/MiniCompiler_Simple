// ParticleDot.qml
// One glowing particle travelling along a cubic curve after a delay, then fading out
// (move(T, a) along the a-arrows; the ε-closure condensing into a DFA state).
import QtQuick
import QtQuick3D
import MiniCompiler.Explainer

Node {
    id: dot

    required property vector3d p0
    required property vector3d p1
    required property vector3d p2
    required property vector3d p3
    required property int delay
    required property int duration
    required property int tone
    required property Node viewCamera
    required property Texture haloTexture

    readonly property color colour: Colors.tone(tone)
    property real fade: 0

    BezierFollower {
        id: path
        p0: dot.p0
        p1: dot.p1
        p2: dot.p2
        p3: dot.p3
    }
    position: path.position
    visible: fade > 0

    SequentialAnimation {
        running: true
        PauseAnimation { duration: dot.delay }
        NumberAnimation { target: dot; property: "fade"; to: 1; duration: 80 }
        NumberAnimation { target: path; property: "t"; from: 0; to: 1; duration: Math.max(1, dot.duration); easing.type: Easing.InOutSine }
        NumberAnimation { target: dot; property: "fade"; to: 0; duration: 250 }
    }

    Model {
        source: "#Sphere"
        scale: Qt.vector3d(0.09, 0.09, 0.09)
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            baseColor: Qt.lighter(dot.colour, 1.5)
            emissiveFactor: Qt.vector3d(dot.colour.r * 3, dot.colour.g * 3, dot.colour.b * 3)
        }
    }
    Billboard {
        viewCamera: dot.viewCamera
        Model {
            source: "#Rectangle"
            scale: Qt.vector3d(0.3, 0.3, 1)
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColorMap: dot.haloTexture
                baseColor: Qt.rgba(dot.colour.r, dot.colour.g, dot.colour.b, 0.9 * dot.fade)
                alphaMode: PrincipledMaterial.Blend
                blendMode: PrincipledMaterial.Screen
            }
        }
    }
}
