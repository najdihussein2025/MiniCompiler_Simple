// Scene.qml
// The 3D narrated explainer of the Automata Lab, driven by `controller` (C++): the automaton
// of the stage (and, during the subset construction, the input NFA above it), particles,
// snap boxes and the test-word token, on a black background with a vignette, depth fog and
// bloom. Overlays: the word strip (top) and the subtitle (bottom).
// Camera: while an animation plays it zooms onto what the current step or move is about, and
// otherwise frames the whole stage. It drifts slowly when idle; drag to orbit, wheel to zoom,
// double-click to reset.
import QtQuick
import QtQuick.Shapes
import QtQuick3D
import QtQuick3D.Helpers
import MiniCompiler.Explainer

Item {
    id: root

    required property ExplainerController controller
    property bool idleDrift: true

    readonly property real speed: controller.speed

    // Camera, in degrees and as a factor of the distance that fits the target.
    readonly property real homePitch: -9
    property real yaw: 0
    property real pitch: homePitch
    property real zoom: 1.0
    property real drift: 0
    property bool interacting: false

    readonly property color backgroundColor: "#060a13"

    // What the camera frames: the focus of the current beat while playing, else everything.
    readonly property bool following: (controller.playing || controller.wordVisible) && controller.hasFocus
    readonly property vector3d targetCenter: following ? controller.focusCenter : controller.sceneCenter
    readonly property vector3d targetExtent: following ? controller.focusExtent : controller.sceneExtent

    readonly property bool subtitleShown: controller.subtitle.length > 0
    // How far the picture is lifted so the subtitle does not hide its bottom.
    readonly property real subtitleLift: subtitleShown
        ? fitDistance * zoom * Math.tan(camera.fieldOfView * Math.PI / 360) * 0.22 : 0

    // Distance at which the target fits the view, for the current window shape.
    readonly property real fitDistance: {
        const e = targetExtent
        const verticalFov = camera.fieldOfView * Math.PI / 180
        const aspect = Math.max(0.2, view.width / Math.max(1, view.height))
        const horizontalFov = 2 * Math.atan(Math.tan(verticalFov / 2) * aspect)
        // A tiny automaton (or focus) is not blown up to fill the view.
        const halfWidth = Math.max(e.x, following ? 640 : 620) / 2 + 30
        // The subtitle covers the bottom of the view: keep room for it.
        const halfHeight = (Math.max(e.y, following ? 340 : 300) / 2 + 30) * (subtitleShown ? 1.3 : 1)
        const distance = Math.max(halfWidth / Math.tan(horizontalFov / 2),
                                  halfHeight / Math.tan(verticalFov / 2))
        return Math.max(220, distance + e.z / 2)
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
                depthFar: camera.z * 2.4
                depthCurve: 1.2
            }
        }

        Node {
            id: pivot
            position: root.targetCenter.minus(Qt.vector3d(0, root.subtitleLift, 0))
            eulerRotation: Qt.vector3d(root.pitch, root.yaw + root.drift, 0)
            Behavior on position { Vector3dAnimation { duration: 900; easing.type: Easing.InOutCubic } }

            PerspectiveCamera {
                id: camera
                z: root.fitDistance * root.zoom
                fieldOfView: 36
                clipNear: 4
                clipFar: 60000
                Behavior on z { NumberAnimation { duration: 900; easing.type: Easing.InOutCubic } }

                // Key light rides with the camera: highlights stay on the visible side.
                DirectionalLight {
                    eulerRotation: Qt.vector3d(-28, -32, 0)
                    color: "#eef3ff"
                    brightness: 1.15
                }
            }
        }

        // Cool rim light from behind and below.
        DirectionalLight {
            eulerRotation: Qt.vector3d(30, 160, 0)
            color: "#3b5cff"
            brightness: 0.45
        }

        // Shared by every arrow (the shader bends it) and every glow.
        EdgeMeshGeometry { id: sharedEdgeMesh }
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

        AutomatonLayer {
            scene: root.controller.secondary
            viewCamera: camera
            haloTexture: sharedHalo
            edgeMesh: sharedEdgeMesh
            speed: root.speed
        }
        AutomatonLayer {
            scene: root.controller.primary
            viewCamera: camera
            haloTexture: sharedHalo
            edgeMesh: sharedEdgeMesh
            speed: root.speed
        }

        Repeater3D {
            model: root.controller.particles
            delegate: ParticleDot {
                viewCamera: camera
                haloTexture: sharedHalo
            }
        }
        Repeater3D {
            model: root.controller.boxes
            delegate: SnapBox {}
        }

        // The test-word token: travels the path move by move; green on accept, red and
        // fading where the run gets stuck.
        Node {
            id: token
            visible: root.controller.tokenVisible && tokenFade > 0
            property real tokenFade: 1
            readonly property color colour: Colors.tone(root.controller.tokenTone)
            BezierFollower {
                id: tokenPath
                p0: root.controller.tokenP0
                p1: root.controller.tokenP1
                p2: root.controller.tokenP2
                p3: root.controller.tokenP3
            }
            position: tokenPath.position.plus(Qt.vector3d(0, 0, 30))
            Connections {
                target: root.controller
                function onTokenChanged() {
                    if (tokenRun.lastSerial !== root.controller.tokenSerial) {
                        tokenRun.lastSerial = root.controller.tokenSerial
                        tokenRun.stop()
                        tokenFadeOut.stop()
                        token.tokenFade = 1
                        tokenPath.t = 0
                        tokenRun.duration = Math.max(1, root.controller.tokenDuration)
                        tokenRun.start()
                    }
                    if (root.controller.tokenFading && !tokenFadeOut.running)
                        tokenFadeOut.start()
                }
            }
            NumberAnimation {
                id: tokenRun
                property int lastSerial: -1
                target: tokenPath
                property: "t"
                to: 1
                easing.type: Easing.InOutSine
            }
            SequentialAnimation {
                id: tokenFadeOut
                PauseAnimation { duration: 700 }
                NumberAnimation { target: token; property: "tokenFade"; to: 0; duration: 1400 }
            }
            Model {
                source: "#Sphere"
                scale: Qt.vector3d(0.22, 0.22, 0.22)
                materials: PrincipledMaterial {
                    baseColor: Qt.lighter(token.colour, 1.4)
                    emissiveFactor: Qt.vector3d(token.colour.r * 2.5 * token.tokenFade,
                                                token.colour.g * 2.5 * token.tokenFade,
                                                token.colour.b * 2.5 * token.tokenFade)
                    opacity: token.tokenFade
                    alphaMode: PrincipledMaterial.Blend
                }
            }
            Billboard {
                viewCamera: camera
                Model {
                    source: "#Rectangle"
                    scale: Qt.vector3d(0.9, 0.9, 1)
                    materials: PrincipledMaterial {
                        lighting: PrincipledMaterial.NoLighting
                        baseColorMap: sharedHalo
                        baseColor: Qt.rgba(token.colour.r, token.colour.g, token.colour.b, 0.9 * token.tokenFade)
                        alphaMode: PrincipledMaterial.Blend
                        blendMode: PrincipledMaterial.Screen
                    }
                }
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
            root.pauseForCamera()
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
            root.pauseForCamera()
            root.zoom = Math.max(0.25, Math.min(4, root.zoom * Math.pow(0.9985, event.angleDelta.y)))
            root.interacting = true
            resumeDrift.restart()
        }
    }

    // Moving the camera (orbit or zoom) during Play pauses it; only Play resumes.
    function pauseForCamera() {
        if (controller.playing)
            controller.command("pause")
    }

    // Entering the full view: zoom and orbit go back to automatic, so the camera can follow.
    Connections {
        target: root.controller
        function onCameraResetSerialChanged() {
            root.interacting = false
            resetCamera.restart()
        }
    }

    // ---- overlays ----

    // Controls of the full view (the side panels are hidden there).
    component ControlButton: Rectangle {
        id: button
        property string text
        property string command
        property bool accent: false
        width: label.implicitWidth + 26
        height: 34
        radius: 8
        color: accent ? (hover.hovered ? "#3b82f6" : "#2563eb")
                      : (hover.hovered ? "#22304d" : "#cc111a2b")
        border.color: accent ? "#60a5fa" : "#33415f"
        Text {
            id: label
            anchors.centerIn: parent
            text: button.text
            color: "white"
            font.pixelSize: 14
            font.bold: button.accent
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: root.controller.command(button.command) }
    }
    Row {
        visible: root.controller.immersive
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 6
        ControlButton { text: qsTr("⏮  Prev"); command: "prev" }
        ControlButton { text: qsTr("Next  ⏭"); command: "next" }
    }
    // Play / Pause (also Space), bottom centre above the subtitle, with why it is paused.
    Column {
        visible: root.controller.immersive
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: subtitleBox.visible ? subtitleBox.height + 42 : 30
        spacing: 8
        Rectangle {
            visible: root.controller.pauseNote.length > 0 && !root.controller.playing
            anchors.horizontalCenter: parent.horizontalCenter
            width: pauseLabel.implicitWidth + 20
            height: pauseLabel.implicitHeight + 8
            radius: height / 2
            color: "#cc111a2b"
            border.color: "#f59e0b"
            Text {
                id: pauseLabel
                anchors.centerIn: parent
                text: root.controller.pauseNote
                color: "#fcd34d"
                font.pixelSize: 12
                font.bold: true
            }
        }
        ControlButton {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.controller.playing ? qsTr("❚❚  Pause") : qsTr("▶  Play")
            command: "toggle"
            accent: true
        }
    }
    Row {
        visible: root.controller.immersive
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 6
        ControlButton {
            text: root.controller.fullScreen ? qsTr("Window") : qsTr("Full screen")
            command: "fullscreen"
        }
        ControlButton { text: qsTr("✕  Exit (Esc)"); command: "exit" }
    }

    Text {
        anchors.centerIn: parent
        visible: root.controller.primary.empty && text.length > 0
        text: root.controller.message
        color: "#7d8aa3"
        font.pixelSize: 15
    }

    // Word strip of the test word: read characters, the current one, the one that failed.
    Row {
        id: wordStrip
        visible: root.controller.wordVisible
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 14
        spacing: 4
        Repeater {
            model: root.controller.wordVisible ? Math.max(1, root.controller.word.length) : 0
            delegate: Rectangle {
                required property int index
                readonly property bool empty: root.controller.word.length === 0
                readonly property bool read: index < root.controller.wordIndex
                readonly property bool failed: index === root.controller.wordFailedIndex
                                               && root.controller.verdict === 4
                readonly property bool current: !read && index === root.controller.wordIndex
                                                && root.controller.verdict === 0
                width: 30
                height: 34
                radius: 6
                color: failed ? Colors.reject
                     : root.controller.verdict === 3 ? Qt.darker(Colors.accept, 2.2)
                     : current ? Colors.symbol
                     : read ? Qt.darker(Colors.active, 2.6) : "#1a2236"
                border.color: failed ? "white" : current ? "white" : read ? Colors.active : "#34405c"
                border.width: current || failed ? 2 : 1
                Behavior on color { ColorAnimation { duration: 250 } }
                Text {
                    anchors.centerIn: parent
                    text: parent.empty ? "ε" : root.controller.word.charAt(parent.index)
                    color: parent.current || parent.failed ? "#0b0f18" : "white"
                    font.family: "Consolas"
                    font.pixelSize: 18
                    font.bold: true
                }
            }
        }
    }
    Text {
        visible: root.controller.wordVisible && root.controller.verdict !== 0
        anchors.top: wordStrip.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 6
        text: root.controller.verdict === 3 ? qsTr("ACCEPTED") : qsTr("REJECTED")
        color: root.controller.verdict === 3 ? Colors.accept : Colors.reject
        font.pixelSize: 15
        font.bold: true
        font.letterSpacing: 3
    }

    // Subtitle: the narration of the current beat.
    Rectangle {
        id: subtitleBox
        visible: root.controller.subtitle.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 30
        width: Math.min(parent.width * 0.86, subtitleText.implicitWidth + 36)
        height: subtitleText.height + 20
        radius: 10
        color: "#cc05080f"
        border.color: "#2a3a5c"
        Text {
            id: subtitleText
            anchors.centerIn: parent
            width: Math.min(root.width * 0.86 - 36, implicitWidth)
            text: root.controller.subtitle
            color: "#eef3ff"
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Math.max(14, Math.min(22, root.height / 30))
        }
    }

    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 10
        visible: !root.controller.primary.empty && !subtitleBox.visible
        text: qsTr("Drag to orbit · Wheel to zoom · Double-click to reset")
        color: "#5b6884"
        font.pixelSize: 11
    }
}
