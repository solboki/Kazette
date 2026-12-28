import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    property bool nextcloud: false
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    function choose(code) {
        if (code === "nextcloud") { nextcloud = true; form.begin() }
        else front.addAccount(code)
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: Math.max(height, column.implicitHeight + 48)
        boundsBehavior: Flickable.StopAtBounds
        QQC2.ScrollBar.vertical: ThinScrollBar {}

        ColumnLayout {
            id: column
            anchors.centerIn: parent
            width: Math.min(root.nextcloud ? 400 : 680, flick.width - 48)
            spacing: 12

            Image { Layout.alignment: Qt.AlignHCenter; source: "qrc:/graphics/kazette.svg"; sourceSize: Qt.size(72, 72) }
            QQC2.Label { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 4; text: qsTr("Welcome to Kazette"); font.pixelSize: 24; font.weight: Font.Bold }
            QQC2.Label {
                Layout.fillWidth: true
                Layout.bottomMargin: 10
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                opacity: 0.7
                text: root.nextcloud ? qsTr("Connect your Nextcloud News account.") : qsTr("Where are your feeds? You can add other accounts later.")
            }
            ServiceList { visible: !root.nextcloud; Layout.fillWidth: true; onChosen: code => root.choose(code) }
            NextcloudForm { id: form; visible: root.nextcloud; Layout.fillWidth: true; onAdvanced: front.addAccount("nextcloud") }
            QQC2.Button { visible: root.nextcloud; Layout.alignment: Qt.AlignHCenter; flat: true; text: qsTr("Choose another service"); onClicked: root.nextcloud = false }
        }
    }
}
