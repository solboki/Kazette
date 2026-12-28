import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Every kind of account the engine can connect to.
GridLayout {
    id: root
    signal chosen(string code)
    columns: width > 520 ? 2 : 1
    columnSpacing: 8
    rowSpacing: 8
    uniformCellWidths: true

    readonly property var known: ({
        "std-rss": [qsTr("On this computer"), qsTr("Feeds read directly from websites, without any account")],
        "nextcloud": ["Nextcloud News", qsTr("Your own server: folders, read and favorite articles stay in sync")],
        "greader": ["Google Reader API", qsTr("%1 and other compatible services").arg("FreshRSS, Miniflux, Inoreader, The Old Reader, BazQux, Reedah")],
        "tt-rss": ["Tiny Tiny RSS", qsTr("Your own Tiny Tiny RSS server")],
        "feedly": ["Feedly", qsTr("Your Feedly subscriptions")],
        "gmail": ["Gmail", qsTr("E-mails shown as articles")],
        "gcalendar": ["Google Calendar", qsTr("Calendar events and reminders")],
        "xmpp": ["XMPP", qsTr("Articles received instantly through XMPP (PubSub)")]
    })

    Repeater {
        model: front.services()
        delegate: QQC2.AbstractButton {
            id: card
            required property var modelData
            readonly property var texts: root.known[modelData.code] ?? [modelData.name, modelData.description]
            objectName: "service-" + modelData.code
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: row.implicitHeight + 22
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: texts[0]
            Accessible.description: texts[1]
            Keys.onReturnPressed: clicked()
            onClicked: root.chosen(modelData.code)
            background: Rectangle {
                radius: 10
                color: Qt.alpha(Kirigami.Theme.textColor, card.down ? 0.12 : card.hovered ? 0.08 : 0.04)
                border.width: card.visualFocus ? 2 : 1
                border.color: card.visualFocus ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, 0.1)
            }
            contentItem: Item {
                implicitHeight: row.implicitHeight
                RowLayout {
                    id: row
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; leftMargin: 12; rightMargin: 12 }
                    spacing: 12
                    Image {
                        source: "image://services/" + card.modelData.code
                        sourceSize: Qt.size(64, 64)
                        Layout.preferredWidth: 30
                        Layout.preferredHeight: 30
                        fillMode: Image.PreserveAspectFit
                        mipmap: true
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        QQC2.Label { Layout.fillWidth: true; text: card.texts[0]; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        QQC2.Label { Layout.fillWidth: true; text: card.texts[1]; font.pixelSize: 12; opacity: 0.65; wrapMode: Text.Wrap }
                    }
                }
            }
        }
    }
}
