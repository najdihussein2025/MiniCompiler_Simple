// EdgeTube.qml
// One arrow with its floating label. ε-arrows are thinner, dimmer and dashed. The effects set
// by C++ are animated here: the arrow draws in along the tube, and a colour either fades in or
// travels along it (light spreading through the ε-closure, the symbol being read). The arrow
// follows the displacement (offset, snap) of the two states it joins.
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
    required property int tone
    required property int toneDelay
    required property bool spread
    required property int toneSerial
    required property int drawDelay
    required property int drawSerial

    required property Node viewCamera
    required property SceneModel layer
    required property Node layerItem
    required property Geometry edgeMesh
    property real speed: 1

    // The curve glides to its new shape when the layout changes (next algorithm step).
    property vector3d c0: p0
    property vector3d c1: p1
    property vector3d c2: p2
    property vector3d c3: p3
    property vector3d labelAt: labelPosition
    Behavior on c0 { enabled: edge.layer.animate; Vector3dAnimation { duration: 600 / edge.speed; easing.type: Easing.InOutCubic } }
    Behavior on c1 { enabled: edge.layer.animate; Vector3dAnimation { duration: 600 / edge.speed; easing.type: Easing.InOutCubic } }
    Behavior on c2 { enabled: edge.layer.animate; Vector3dAnimation { duration: 600 / edge.speed; easing.type: Easing.InOutCubic } }
    Behavior on c3 { enabled: edge.layer.animate; Vector3dAnimation { duration: 600 / edge.speed; easing.type: Easing.InOutCubic } }
    Behavior on labelAt { enabled: edge.layer.animate; Vector3dAnimation { duration: 600 / edge.speed; easing.type: Easing.InOutCubic } }

    readonly property vector3d fromShift: layerItem.shiftOf(fromId, layerItem.revision)
    readonly property vector3d toShift: layerItem.shiftOf(toId, layerItem.revision)

    property real drawProgress: 1
    property real glowStrength: 0
    property real glowProgress: 1
    property color glowColor: Colors.active

    function retone() {
        glowAnimation.stop()
        if (tone === 0) {
            if (!layer.animate)
                glowStrength = 0
            else
                fadeOut.restart()
            return
        }
        glowColor = Colors.tone(tone)
        if (!layer.animate) {
            glowStrength = 1
            glowProgress = 1
            return
        }
        glowAnimation.pause = Math.max(0, toneDelay)
        glowAnimation.travel = spread
        glowAnimation.start()
    }
    // A model row updates its properties one by one, in no fixed order: the effects are
    // applied once all of them are current (Qt.callLater runs after the update).
    onToneSerialChanged: Qt.callLater(retone)
    onDrawSerialChanged: {
        if (layer.animate)
            drawProgress = 0     // hidden at once; the draw-in starts after the update
        Qt.callLater(startDraw)
    }
    function startDraw() {
        drawAnimation.stop()
        if (!layer.animate) {
            drawProgress = 1
            return
        }
        drawProgress = 0
        drawAnimation.pause = Math.max(0, drawDelay)
        drawAnimation.start()
    }
    Component.onCompleted: {
        if (tone !== 0) {
            glowColor = Colors.tone(tone)
            glowStrength = 1
        }
    }

    SequentialAnimation {
        id: glowAnimation
        property int pause: 0
        property bool travel: false
        PauseAnimation { duration: glowAnimation.pause }
        ScriptAction {
            script: {
                edge.glowProgress = glowAnimation.travel ? 0 : 1
                edge.glowStrength = glowAnimation.travel ? 1 : edge.glowStrength
            }
        }
        ParallelAnimation {
            NumberAnimation { target: edge; property: "glowProgress"; to: 1; duration: (glowAnimation.travel ? 650 : 1) / edge.speed; easing.type: Easing.InOutSine }
            NumberAnimation { target: edge; property: "glowStrength"; to: 1; duration: 300 / edge.speed }
        }
    }
    NumberAnimation { id: fadeOut; target: edge; property: "glowStrength"; to: 0; duration: 300 / edge.speed }
    SequentialAnimation {
        id: drawAnimation
        property int pause: 0
        PauseAnimation { duration: drawAnimation.pause }
        NumberAnimation { target: edge; property: "drawProgress"; to: 1; duration: 650 / edge.speed; easing.type: Easing.InOutQuad }
    }

    ArrowMesh {
        edgeMesh: edge.edgeMesh
        p0: edge.c0.plus(edge.fromShift)
        p1: edge.c1.plus(edge.fromShift)
        p2: edge.c2.plus(edge.toShift)
        p3: edge.c3.plus(edge.toShift)
        dashed: edge.epsilon
        radius: edge.epsilon ? 1.05 : 1.6
        arrowLength: edge.epsilon ? 11 : 13
        arrowRadius: edge.epsilon ? 4.0 : 5.0
        progress: edge.drawProgress
        baseColor: edge.layer.dimmed ? (edge.epsilon ? "#34405c" : "#6d7fa6")
                                     : (edge.epsilon ? "#46557a" : "#a6bbe6")
        emissive: edge.epsilon ? Qt.rgba(0.05, 0.07, 0.13, 1) : Qt.rgba(0.15, 0.21, 0.36, 1)
        glowColor: edge.glowColor
        glowStrength: edge.glowStrength
        glowProgress: edge.glowProgress
    }

    Billboard {
        viewCamera: edge.viewCamera
        position: edge.labelAt.plus(edge.fromShift.plus(edge.toShift).times(0.5))
        scale: Qt.vector3d(0.5, 0.5, 0.5)
        Rectangle {
            x: -width / 2
            y: -height / 2
            width: symbols.implicitWidth + 16
            height: symbols.implicitHeight + 4
            radius: height / 2
            opacity: edge.drawProgress
            color: edge.glowStrength > 0.5 ? Qt.rgba(edge.glowColor.r * 0.25, edge.glowColor.g * 0.25,
                                                     edge.glowColor.b * 0.25, 0.9)
                                           : (edge.epsilon ? "#99080d18" : "#cc0a1222")
            border.color: edge.glowStrength > 0.5 ? edge.glowColor : (edge.epsilon ? "#33475f88" : "#664f6ea8")
            border.width: 1
            Text {
                id: symbols
                anchors.centerIn: parent
                text: edge.label
                color: edge.glowStrength > 0.5 ? "white" : (edge.epsilon ? "#7f93b8" : "#e3ecff")
                font.family: "Consolas"
                font.pixelSize: 30
            }
        }
    }
}
