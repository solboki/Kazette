import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

// Overlay scroll bar: lies in the margin and shows only when useful.
T.ScrollBar {
    id: bar
    implicitWidth: 9
    padding: 2
    minimumSize: 0.06
    visible: size < 1
    contentItem: Rectangle {
        implicitWidth: 5
        radius: 3
        color: Kirigami.Theme.textColor
        opacity: bar.pressed ? 0.5 : bar.hovered ? 0.35 : bar.active ? 0.22 : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }
}
