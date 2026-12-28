import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

// Flat round-cornered button used everywhere in the window.
T.AbstractButton {
    id: control
    property string tip
    property bool active: false
    property color activeColor: Kirigami.Theme.highlightColor

    implicitWidth: 34
    implicitHeight: 34
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : 0.35
    Accessible.name: tip

    background: Rectangle {
        radius: 8
        color: Kirigami.Theme.textColor
        opacity: control.down ? 0.14 : control.hovered || control.visualFocus ? 0.08 : 0
        Behavior on opacity { NumberAnimation { duration: 90 } }
    }
    contentItem: Item {
        Glyph {
            anchors.centerIn: parent
            width: 18
            height: 18
            name: control.icon.name
            color: control.active ? control.activeColor : Kirigami.Theme.textColor
        }
    }
    QQC2.ToolTip.visible: hovered && tip.length > 0
    QQC2.ToolTip.delay: 600
    QQC2.ToolTip.text: tip
}
