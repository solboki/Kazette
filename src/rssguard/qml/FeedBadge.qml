import QtQuick
import org.kde.kirigami as Kirigami

// Icon of a feed, or its initial on a stable colour when it has none.
Item {
    id: badge
    property string name
    property string iconUrl
    readonly property int hue: {
        let h = 0
        for (let i = 0; i < name.length; i++) h = (h * 31 + name.charCodeAt(i)) % 360
        return h
    }

    Rectangle {
        anchors.fill: parent
        visible: badge.iconUrl.length === 0
        radius: width * 0.28
        color: Qt.hsla(badge.hue / 360, 0.42, 0.5, 1)
        Text {
            anchors.centerIn: parent
            text: badge.name.charAt(0).toUpperCase()
            color: "white"
            font.pixelSize: parent.height * 0.62
            font.weight: Font.DemiBold
        }
    }
    Image {
        anchors.fill: parent
        visible: badge.iconUrl.length > 0
        source: badge.iconUrl
        sourceSize: Qt.size(64, 64)
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }
}
