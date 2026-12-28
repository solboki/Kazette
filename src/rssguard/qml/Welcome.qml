import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    property bool working: false
    onVisibleChanged: if (visible) server.forceActiveFocus()
    Component.onCompleted: if (visible) server.forceActiveFocus()
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    function submit() {
        if (!go.enabled) return
        root.working = true
        error.text = ""
        // Let the button change before the (blocking) network test.
        Qt.callLater(() => {
            const message = front.connectNextcloud(server.text, user.text, password.text)
            root.working = false
            error.text = message
            if (message.length === 0) password.text = ""
        })
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(400, parent.width - 48)
        spacing: 12

        Image { Layout.alignment: Qt.AlignHCenter; source: "qrc:/graphics/kazette.svg"; sourceSize: Qt.size(88, 88) }
        QQC2.Label { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6; text: qsTr("Bienvenue dans Kazette"); font.pixelSize: 24; font.weight: Font.Bold }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            opacity: 0.7
            text: qsTr("Connectez votre compte Nextcloud News pour retrouver vos flux, vos favoris et ce que vous avez déjà lu.")
        }
        QQC2.TextField { id: server; Layout.fillWidth: true; placeholderText: qsTr("Adresse du serveur, par exemple cloud.exemple.fr"); inputMethodHints: Qt.ImhUrlCharactersOnly; onAccepted: user.forceActiveFocus() }
        QQC2.TextField { id: user; Layout.fillWidth: true; placeholderText: qsTr("Identifiant"); onAccepted: password.forceActiveFocus() }
        QQC2.TextField { id: password; Layout.fillWidth: true; placeholderText: qsTr("Mot de passe d'application"); echoMode: TextInput.Password; onAccepted: root.submit() }
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: 12
            opacity: 0.6
            text: qsTr("À créer dans Nextcloud : Paramètres personnels → Sécurité → Appareils et sessions.")
        }
        Kirigami.InlineMessage { id: error; Layout.fillWidth: true; type: Kirigami.MessageType.Error; visible: text.length > 0 }
        QQC2.Button {
            id: go
            Layout.fillWidth: true
            Layout.topMargin: 4
            enabled: !root.working && server.text.length > 0 && user.text.length > 0 && password.text.length > 0
            text: root.working ? qsTr("Connexion…") : qsTr("Se connecter")
            highlighted: true
            onClicked: root.submit()
        }
        QQC2.Button { Layout.alignment: Qt.AlignHCenter; flat: true; text: qsTr("Utiliser un autre service"); onClicked: front.addOtherAccount() }
    }
}
