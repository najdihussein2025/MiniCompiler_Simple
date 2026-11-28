// Billboard.qml
// A node that always turns to face the camera, so the 2D items inside it (labels, glows)
// read straight on from any orbit angle. Its local +z points towards the camera.
import QtQuick
import QtQuick3D

Node {
    required property Node viewCamera
    rotation: viewCamera ? viewCamera.sceneRotation : Qt.quaternion(1, 0, 0, 0)
}
