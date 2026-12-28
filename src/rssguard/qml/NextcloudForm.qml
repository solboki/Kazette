import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: root
    property bool working: false
    signal connected()
    signal advanced()
    spacing: 12

    function begin() { error.text = ""; password.text = ""; server.forceActiveFocus() }
    function submit() {
        if (!go.enabled) return
        root.working = true
        error.text = ""
        // Let the button change before the (blocking) network test.
        Qt.callLater(() => {
            const message = front.connectNextcloud(server.text, user.text, password.text)
            root.working = false
            error.text = message
            if (message.length === 0) { password.text = ""; root.connected() }
        })
    }

    QQC2.TextField { id: server; Layout.fillWidth: true; placeholderText: qsTr("Server address, for example cloud.example.com"); inputMethodHints: Qt.ImhUrlCharactersOnly; onAccepted: user.forceActiveFocus() }
    QQC2.TextField { id: user; Layout.fillWidth: true; placeholderText: qsTr("User name"); onAccepted: password.forceActiveFocus() }
    QQC2.TextField { id: password; Layout.fillWidth: true; placeholderText: qsTr("App password"); echoMode: TextInput.Password; onAccepted: root.submit() }
    QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        font.pixelSize: 12
        opacity: 0.6
        text: qsTr("Create it in Nextcloud: Personal settings → Security → Devices & sessions.")
    }
    Kirigami.InlineMessage { id: error; Layout.fillWidth: true; type: Kirigami.MessageType.Error; visible: text.length > 0 }
    QQC2.Button {
        id: go
        Layout.fillWidth: true
        enabled: !root.working && server.text.length > 0 && user.text.length > 0 && password.text.length > 0
        text: root.working ? qsTr("Connecting…") : qsTr("Connect")
        highlighted: true
        onClicked: root.submit()
    }
    QQC2.Button { Layout.alignment: Qt.AlignHCenter; flat: true; text: qsTr("Advanced options…"); onClicked: root.advanced() }
}
