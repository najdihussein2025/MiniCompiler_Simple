// StateNode.qml
// One state: a glossy sphere with a soft glow, its label written on it (or under it when long),
// the NFA set of a DFA state underneath, and a translucent outer ring when it is accepting.
// The effects set by C++ (SceneModel) are animated here: colour tone, flash, pop-in from depth,
// Moore group colour, offset (groups pushed apart, merges) and the Thompson snap.
import QtQuick
import QtQuick3D
import MiniCompiler.Explainer

Node {
    id: node

    // From SceneModel.nodes (one row per state).
    required property int stateId
    required property string label
    required property string note
    required property bool longLabel
    required property vector3d center
    required property bool accepting
    required property bool isStart
    required property int tone
    required property int toneDelay
    required property int toneSerial
    required property int flashTone
    required property int flashDelay
    required property int flashSerial
    required property int appearDelay
    required property int appearSerial
    required property int group
    required property vector3d offset
    required property vector3d snapFrom
    required property int snapDuration
    required property int snapSerial

    required property Node viewCamera
    required property Texture haloTexture
    required property SceneModel layer
    required property Node layerItem          // AutomatonLayer: arrows read this state's shift
    property real speed: 1
    property real radius: 24
    property real ringRadius: 33

    // Displacement the arrows must follow (offset + snap), and the animated values.
    readonly property vector3d shift: shownOffset.plus(snapOffset)
    property vector3d shownCenter: center
    property vector3d shownOffset: offset
    property vector3d snapOffset: Qt.vector3d(0, 0, 0)
    property color tint: Colors.idle
    property real flashLevel: 0
    property real appearProgress: 1

    readonly property color restColor: tone !== 0 ? Colors.tone(tone)
                                     : group >= 0 ? Colors.group(group)
                                     : layer.dimmed ? Qt.darker(Colors.idle, 1.5) : Colors.idle
    readonly property real glowAmount: (tone !== 0 ? 0.5 : group >= 0 ? 0.4 : layer.dimmed ? 0.12 : 0.22)
                                       + flashLevel * 1.4
    readonly property color flashColor: Colors.tone(flashTone)

    Behavior on shownCenter { enabled: node.layer.animate; Vector3dAnimation { duration: 600 / node.speed; easing.type: Easing.InOutCubic } }
    Behavior on shownOffset { enabled: node.layer.animate; Vector3dAnimation { duration: 750 / node.speed; easing.type: Easing.InOutCubic } }

    position: shownCenter.plus(shift).plus(Qt.vector3d(0, 0, -420 * (1 - appearProgress)))
    scale: Qt.vector3d(appearProgress, appearProgress, appearProgress).times(1 + 0.22 * flashLevel)

    function retint(delay) {
        tintAnimation.stop()
        if (!layer.animate) {
            tint = restColor
            return
        }
        tintAnimation.pause = Math.max(0, delay)
        tintAnimation.to = restColor
        tintAnimation.start()
    }
    // A model row updates its properties one by one, in no fixed order: the effects are
    // applied once all of them are current (Qt.callLater runs after the update).
    function retintFromTone() { retint(toneDelay) }
    function retintFromGroup() { retint(0) }
    onToneSerialChanged: Qt.callLater(retintFromTone)
    onGroupChanged: Qt.callLater(retintFromGroup)
    onFlashSerialChanged: Qt.callLater(startFlash)
    onAppearSerialChanged: {
        if (layer.animate)
            appearProgress = 0   // hidden at once; the pop-in starts after the update
        Qt.callLater(startAppear)
    }
    onSnapSerialChanged: Qt.callLater(startSnap)
    function startFlash() {
        if (!layer.animate)
            return
        flashAnimation.pause = Math.max(0, flashDelay)
        flashAnimation.restart()
    }
    function startAppear() {
        appearAnimation.stop()
        if (!layer.animate) {
            appearProgress = 1
            return
        }
        appearProgress = 0
        appearAnimation.pause = Math.max(0, appearDelay)
        appearAnimation.start()
    }
    function startSnap() {
        snapAnimation.stop()
        if (!layer.animate) {
            snapOffset = Qt.vector3d(0, 0, 0)
            return
        }
        snapOffset = snapFrom
        snapAnimation.duration = Math.max(1, snapDuration)
        snapAnimation.start()
    }
    Component.onCompleted: {
        tint = restColor
        layerItem.register(stateId, node)
    }
    Component.onDestruction: layerItem.unregister(stateId, node)

    SequentialAnimation {
        id: tintAnimation
        property int pause: 0
        property color to
        PauseAnimation { duration: tintAnimation.pause }
        ColorAnimation { target: node; property: "tint"; to: tintAnimation.to; duration: 380 / node.speed }
    }
    SequentialAnimation {
        id: flashAnimation
        property int pause: 0
        PauseAnimation { duration: flashAnimation.pause }
        NumberAnimation { target: node; property: "flashLevel"; to: 1; duration: 140 / node.speed }
        NumberAnimation { target: node; property: "flashLevel"; to: 0; duration: 700 / node.speed; easing.type: Easing.OutQuad }
    }
    SequentialAnimation {
        id: appearAnimation
        property int pause: 0
        PauseAnimation { duration: appearAnimation.pause }
        NumberAnimation { target: node; property: "appearProgress"; to: 1; duration: 700 / node.speed; easing.type: Easing.OutBack }
        NumberAnimation { target: node; property: "flashLevel"; to: 1; duration: 120 / node.speed }
        NumberAnimation { target: node; property: "flashLevel"; to: 0; duration: 600 / node.speed }
    }
    Vector3dAnimation {
        id: snapAnimation
        target: node
        property: "snapOffset"
        to: Qt.vector3d(0, 0, 0)
        easing.type: Easing.OutBack
    }

    Model {
        source: "#Sphere"
        scale: Qt.vector3d(node.radius / 50, node.radius / 50, node.radius / 50)
        materials: PrincipledMaterial {
            baseColor: Qt.darker(node.tint, 2.3)
            metalness: 0.0
            roughness: 0.12
            clearcoatAmount: 1.0
            clearcoatRoughnessAmount: 0.03
            emissiveFactor: Qt.vector3d(node.tint.r * node.glowAmount + node.flashColor.r * node.flashLevel,
                                        node.tint.g * node.glowAmount + node.flashColor.g * node.flashLevel,
                                        node.tint.b * node.glowAmount + node.flashColor.b * node.flashLevel)
        }
    }

    // The accepting ring turns with the camera, so it always reads as a ring.
    Model {
        visible: node.accepting
        rotation: node.viewCamera ? node.viewCamera.sceneRotation : Qt.quaternion(1, 0, 0, 0)
        geometry: TorusGeometry { majorRadius: node.ringRadius; minorRadius: 1.5 }
        materials: PrincipledMaterial {
            baseColor: Qt.tint(node.tint, "#80e8fff0")
            emissiveFactor: Qt.vector3d(0.25, 0.4, 0.38)
            opacity: node.layer.dimmed ? 0.3 : 0.6
            alphaMode: PrincipledMaterial.Blend
            roughness: 0.3
            cullMode: Material.NoCulling
        }
    }

    Billboard {
        viewCamera: node.viewCamera

        // Soft glow: a camera-facing quad with a radial gradient, blended (blended objects do
        // not write depth, so it never hides an arrow behind it).
        Model {
            source: "#Rectangle"
            readonly property real size: node.radius * (4.4 + 1.6 * node.flashLevel)
            scale: Qt.vector3d(size / 100, size / 100, 1)
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColorMap: node.haloTexture
                baseColor: Qt.rgba(node.tint.r, node.tint.g, node.tint.b,
                                   Math.min(0.7, 0.14 + node.glowAmount * 0.45))
                alphaMode: PrincipledMaterial.Blend
                blendMode: PrincipledMaterial.Screen
            }
        }

        // A short label on the front of the sphere. Text is drawn at twice the size and
        // scaled down: crisper.
        Node {
            visible: !node.longLabel
            z: node.radius + 1
            scale: Qt.vector3d(0.5, 0.5, 0.5)
            Text {
                x: -width / 2
                y: -height / 2
                text: node.label
                color: node.layer.dimmed ? "#c8d4ee" : "white"
                font.family: "Segoe UI"
                font.pixelSize: node.label.length > 3 ? 26 : 34
                font.bold: true
                style: Text.Outline
                styleColor: "#a0000000"
            }
        }
        // A long label (a merged state "{D0,D2,D3}") goes under the sphere on a pill.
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
                border.color: Qt.rgba(node.tint.r, node.tint.g, node.tint.b, 0.6)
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
        // The NFA set of a DFA state, under the sphere (and under a long label).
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
                    color: node.tone !== 0 ? Qt.lighter(node.tint, 1.2) : "#93a8cc"
                    font.family: "Consolas"
                    font.pixelSize: 26
                }
            }
        }
    }
}
