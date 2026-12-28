import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

// Number of unread articles.
Rectangle {
    property int count: 0
    property alias text: label.text
    property bool strong: false
    visible: count > 0
    implicitHeight: 20
    implicitWidth: Math.max(26, label.implicitWidth + 14)
    radius: height / 2
    color: Qt.alpha(Kirigami.Theme.highlightColor, strong ? 0.42 : 0.26)
    QQC2.Label {
        id: label
        anchors.centerIn: parent
        text: parent.count > 9999 ? "9999+" : parent.count
        font.pixelSize: 12
        font.weight: Font.DemiBold
        font.features: ({ "tnum": 1 })
    }
}
