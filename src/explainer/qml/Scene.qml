// Scene.qml
// Placeholder of the 3D explainer scene (Stage 0: proves the Qt Quick 3D wiring builds).
import QtQuick
import QtQuick3D

View3D {
    environment: SceneEnvironment {
        clearColor: "black"
        backgroundMode: SceneEnvironment.Color
    }
    PerspectiveCamera { z: 300 }
    DirectionalLight {}
    Model {
        source: "#Sphere"
        materials: PrincipledMaterial { baseColor: "#4aa8ff" }
    }
}
