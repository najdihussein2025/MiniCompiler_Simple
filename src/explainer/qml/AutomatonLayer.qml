// AutomatonLayer.qml
// One automaton of the scene (a SceneModel): its start arrow, arrows and states, placed at the
// layer's origin. It also lets each arrow find the displacement of the states it joins.
import QtQuick
import QtQuick3D
import MiniCompiler.Explainer

Node {
    id: layerRoot

    required property SceneModel scene
    required property Node viewCamera
    required property Texture haloTexture
    required property Geometry edgeMesh
    property real speed: 1

    // State id -> its StateNode; `revision` changes when the map does, so bindings refresh.
    property var nodeItems: ({})
    property int revision: 0
    function register(stateId, item) {
        nodeItems[stateId] = item
        revision++
    }
    function unregister(stateId, item) {
        if (nodeItems[stateId] === item) {
            delete nodeItems[stateId]
            revision++
        }
    }
    function shiftOf(stateId, rev) {
        const item = nodeItems[stateId]
        return item ? item.shift : Qt.vector3d(0, 0, 0)
    }

    position: scene.origin

    // Start arrow, coming in from outside the picture.
    ArrowMesh {
        visible: !layerRoot.scene.empty
        edgeMesh: layerRoot.edgeMesh
        p0: layerRoot.scene.startFrom
        p3: layerRoot.scene.startTo
        p1: p0.times(2 / 3).plus(p3.times(1 / 3))
        p2: p0.times(1 / 3).plus(p3.times(2 / 3))
        radius: 1.8
        arrowLength: 14
        arrowRadius: 5.5
        baseColor: layerRoot.scene.dimmed ? "#7c8db3" : "#c9d8ff"
        emissive: Qt.rgba(0.25, 0.32, 0.5, 1)
    }

    Repeater3D {
        model: layerRoot.scene.edges
        delegate: EdgeTube {
            viewCamera: layerRoot.viewCamera
            layer: layerRoot.scene
            layerItem: layerRoot
            edgeMesh: layerRoot.edgeMesh
            speed: layerRoot.speed
        }
    }

    Repeater3D {
        model: layerRoot.scene.nodes
        delegate: StateNode {
            viewCamera: layerRoot.viewCamera
            haloTexture: layerRoot.haloTexture
            layer: layerRoot.scene
            layerItem: layerRoot
            speed: layerRoot.speed
            radius: layerRoot.scene.stateRadius
            ringRadius: layerRoot.scene.ringRadius
        }
    }
}
