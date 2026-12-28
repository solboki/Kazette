import QtQuick
import org.kde.kirigami as Kirigami

// Thin separator between two columns, easy to grab.
Item {
    id: grip
    signal moved(real position)
    z: 1
    width: 1
    height: parent.height
    Rectangle { anchors.fill: parent; color: Kirigami.Theme.textColor; opacity: area.pressed || area.containsMouse ? 0.35 : 0.1 }
    MouseArea {
        id: area
        anchors.fill: parent
        anchors.margins: -4
        hoverEnabled: true
        cursorShape: Qt.SplitHCursor
        preventStealing: true
        onPositionChanged: mouse => { if (pressed) grip.moved(mapToItem(grip.parent, mouse.x, 0).x) }
    }
}
