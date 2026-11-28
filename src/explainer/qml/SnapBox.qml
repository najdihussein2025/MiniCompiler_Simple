// SnapBox.qml
// Thompson: a translucent box around one of the machines an operator combines. It starts
// `from` away and snaps into place together with its states, then fades.
import QtQuick
import QtQuick3D

Node {
    id: box

    required property vector3d center
    required property vector3d boxSize
    required property vector3d from
    required property int delay
    required property int duration

    property vector3d shift: from
    property real fade: 0
    position: center.plus(shift)

    SequentialAnimation {
        running: true
        PauseAnimation { duration: box.delay }
        ParallelAnimation {
            NumberAnimation { target: box; property: "fade"; to: 1; duration: 200 }
            Vector3dAnimation { target: box; property: "shift"; to: Qt.vector3d(0, 0, 0); duration: Math.max(1, box.duration); easing.type: Easing.OutBack }
        }
        PauseAnimation { duration: 500 }
        NumberAnimation { target: box; property: "fade"; to: 0; duration: 500 }
    }

    Model {
        source: "#Cube"
        scale: box.boxSize.times(0.01)
        materials: PrincipledMaterial {
            baseColor: Qt.rgba(0.2, 0.85, 1.0, 0.07 * box.fade)
            emissiveFactor: Qt.vector3d(0.01, 0.05, 0.07)
            alphaMode: PrincipledMaterial.Blend
            cullMode: Material.NoCulling
            depthDrawMode: Material.NeverDepthDraw
        }
    }
}
