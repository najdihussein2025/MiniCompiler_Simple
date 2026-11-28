// Colors.qml
// The colour language of the explainer (the same numbers as Tone in SceneModel.h):
// idle dim white-blue, current set / ε-closure cyan, symbol being read amber, accepting
// green, dead / rejected red. Moore groups get one colour each.
pragma Singleton
import QtQuick

QtObject {
    readonly property color idle: "#8fb0ee"
    readonly property color active: "#33e1ff"
    readonly property color symbol: "#ffb02e"
    readonly property color accept: "#3dff8e"
    readonly property color reject: "#ff4057"
    readonly property var groups: ["#6f9dff", "#ff9a3c", "#2ee6a8", "#e46bff", "#ffd93d", "#ff5f8f",
                                   "#5ad1ff", "#b6ff5a"]

    function tone(t) {
        switch (t) {
        case 1: return active
        case 2: return symbol
        case 3: return accept
        case 4: return reject
        default: return idle
        }
    }

    function group(g) {
        return groups[((g % groups.length) + groups.length) % groups.length]
    }
}
