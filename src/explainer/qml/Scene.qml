// Scene.qml
// The 3D explainer scene of the Automata Lab: states and arrows of the automaton held by
// `sceneModel` (C++), on a black background with a vignette and depth fog. The camera drifts
// slowly while idle; drag to orbit, wheel to zoom, double-click to reset.
import QtQuick
import QtQuick.Shapes
import QtQuick3D
import QtQuick3D.Helpers
import MiniCompiler.Explainer

Item {
    id: root

    required property SceneModel sceneModel
    property bool idleDrift: true

    // Camera, in degrees and as a factor of the distance that fits the whole automaton.
    readonly property real homePitch: -9
    property real yaw: 0
    property real pitch: homePitch
    property real zoom: 1.0
    property real drift: 0
    property bool interacting: false

    readonly property color backgroundColor: "#060a13"

    // Distance at which the whole automaton fits the view, for the current window shape.
    readonly property real fitDistance: {
        const e = sceneModel.extent
        const verticalFov = camera.fieldOfView * Math.PI / 180
        const aspect = Math.max(0.2, view.width / Math.max(1, view.height))
        const horizontalFov = 2 * Math.atan(Math.tan(verticalFov / 2) * aspect)
        // A tiny automaton is not blown up to fill the view: at least this much is framed.
        const halfWidth = Math.max(e.x, 620) / 2 + 30
        const halfHeight = Math.max(e.y, 300) / 2 + 30
        const distance = Math.max(halfWidth / Math.tan(horizontalFov / 2),
                                  halfHeight / Math.tan(verticalFov / 2))
        return Math.max(260, distance + e.z / 2)
    }

    Rectangle {
        anchors.fill: parent
        color: root.backgroundColor
    }

    View3D {
        id: view
        anchors.fill: parent
        camera: camera

        environment: ExtendedSceneEnvironment {
            backgroundMode: SceneEnvironment.Color
            clearColor: root.backgroundColor
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
            tonemapMode: SceneEnvironment.TonemapModeFilmic

            glowEnabled: true
            glowQualityHigh: true
            glowStrength: 1.15
            glowIntensity: 0.9
            glowBloom: 0.35
            glowHDRMinimumValue: 0.45
            glowBlendMode: ExtendedSceneEnvironment.GlowBlendMode.Additive
            glowLevel: ExtendedSceneEnvironment.GlowLevel.Two | ExtendedSceneEnvironment.GlowLevel.Three
                       | ExtendedSceneEnvironment.GlowLevel.Four

            vignetteEnabled: true
            vignetteColor: "black"
            vignetteStrength: 2.2
            vignetteRadius: 0.32

            // States far from the camera sink into the background.
            fog: Fog {
                enabled: true
                color: root.backgroundColor
                density: 0.9
                depthEnabled: true
                depthNear: camera.z * 0.92
                depthFar: camera.z * 2.1
                depthCurve: 1.2
            }
        }

        Node {
            id: pivot
            position: root.sceneModel.center
            eulerRotation: Qt.vector3d(root.pitch, root.yaw + root.drift, 0)
            Behavior on position { Vector3dAnimation { duration: 650; easing.type: Easing.OutCubic } }

            PerspectiveCamera {
                id: camera
                z: root.fitDistance * root.zoom
                fieldOfView: 36
                clipNear: 4
                clipFar: 60000
                Behavior on z { NumberAnimation { duration: 450; easing.type: Easing.OutCubic } }

                // Key light rides with the camera: highlights stay on the visible side.
                DirectionalLight {
                    eulerRotation: Qt.vector3d(-28, -32, 0)
                    color: "#eef3ff"
                    brightness: 1.15
                }
            }
        }

        // White radial gradient, rendered once and shared by every state's glow.
        Texture {
            id: sharedHalo
            sourceItem: Shape {
                width: 128
                height: 128
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: 64; centerY: 64; focalX: 64; focalY: 64
                        centerRadius: 64; focalRadius: 0
                        GradientStop { position: 0.0; color: "#ffffffff" }
                        GradientStop { position: 0.45; color: "#40ffffff" }
                        GradientStop { position: 1.0; color: "#00ffffff" }
                    }
                    PathRectangle { width: 128; height: 128 }
                }
            }
        }

        // Cool rim light from behind and below.
        DirectionalLight {
            eulerRotation: Qt.vector3d(30, 160, 0)
            color: "#3b5cff"
            brightness: 0.45
        }

        // Start arrow, coming in from outside the picture.
        Model {
            visible: !root.sceneModel.empty
            geometry: TubeGeometry {
                p0: root.sceneModel.startFrom
                p3: root.sceneModel.startTo
                p1: p0.times(2 / 3).plus(p3.times(1 / 3))
                p2: p0.times(1 / 3).plus(p3.times(2 / 3))
                radius: 1.8
                arrowLength: 14
                arrowRadius: 5.5
            }
            materials: PrincipledMaterial {
                baseColor: "#c9d8ff"
                emissiveFactor: Qt.vector3d(0.25, 0.32, 0.5)
                roughness: 0.3
                cullMode: Material.NoCulling
            }
        }

        Repeater3D {
            model: root.sceneModel.edges
            delegate: EdgeTube { viewCamera: camera }
        }

        Repeater3D {
            model: root.sceneModel.nodes
            delegate: StateNode {
                viewCamera: camera
                haloTexture: sharedHalo
                radius: root.sceneModel.stateRadius
                ringRadius: root.sceneModel.ringRadius
            }
        }
    }

    // Slow idle drift: the camera sways a few degrees left and right.
    SequentialAnimation on drift {
        running: root.idleDrift && !root.interacting
        loops: Animation.Infinite
        NumberAnimation { to: 5; duration: 9000; easing.type: Easing.InOutSine }
        NumberAnimation { to: -5; duration: 9000; easing.type: Easing.InOutSine }
    }

    ParallelAnimation {
        id: resetCamera
        NumberAnimation { target: root; property: "yaw"; to: 0; duration: 600; easing.type: Easing.OutCubic }
        NumberAnimation { target: root; property: "pitch"; to: root.homePitch; duration: 600; easing.type: Easing.OutCubic }
        NumberAnimation { target: root; property: "zoom"; to: 1; duration: 600; easing.type: Easing.OutCubic }
        NumberAnimation { target: root; property: "drift"; to: 0; duration: 600; easing.type: Easing.OutCubic }
    }

    Timer {
        id: resumeDrift
        interval: 2500
        onTriggered: root.interacting = false
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        property real lastX: 0
        property real lastY: 0

        onPressed: (event) => {
            resetCamera.stop()
            resumeDrift.stop()
            root.interacting = true
            lastX = event.x
            lastY = event.y
        }
        onPositionChanged: (event) => {
            root.yaw -= (event.x - lastX) * 0.3
            root.pitch = Math.max(-75, Math.min(75, root.pitch - (event.y - lastY) * 0.3))
            lastX = event.x
            lastY = event.y
        }
        onReleased: resumeDrift.restart()
        onDoubleClicked: {
            root.interacting = true
            resetCamera.restart()
            resumeDrift.restart()
        }
        onWheel: (event) => {
            root.zoom = Math.max(0.25, Math.min(4, root.zoom * Math.pow(0.9985, event.angleDelta.y)))
            root.interacting = true
            resumeDrift.restart()
        }
    }

    Text {
        anchors.centerIn: parent
        visible: root.sceneModel.empty && text.length > 0
        text: root.sceneModel.message
        color: "#7d8aa3"
        font.pixelSize: 15
    }

    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 10
        visible: !root.sceneModel.empty
        text: qsTr("Drag to orbit · Wheel to zoom · Double-click to reset")
        color: "#5b6884"
        font.pixelSize: 11
    }
}
