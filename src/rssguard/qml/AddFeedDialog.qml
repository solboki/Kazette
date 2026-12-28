import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog
    title: qsTr("S'abonner à un flux")
    preferredWidth: 440
    padding: 20
    standardButtons: Kirigami.Dialog.Cancel

    function submit() {
        if (address.text.trim().length === 0) return
        const message = front.addFeed(address.text, folder.currentValue)
        problem.text = message
        if (message.length === 0) dialog.close()
    }
    onAboutToShow: { address.text = ""; problem.text = ""; folder.model = front.folders() }
    onOpened: address.forceActiveFocus()

    customFooterActions: Kirigami.Action {
        text: qsTr("S'abonner")
        icon.name: "list-add"
        enabled: address.text.trim().length > 0
        onTriggered: dialog.submit()
    }

    ColumnLayout {
        spacing: 10
        QQC2.TextField { id: address; Layout.fillWidth: true; placeholderText: qsTr("Adresse du site ou du flux"); onAccepted: dialog.submit() }
        QQC2.ComboBox { id: folder; Layout.fillWidth: true; textRole: "title"; valueRole: "key" }
        Kirigami.InlineMessage { id: problem; Layout.fillWidth: true; type: Kirigami.MessageType.Error; visible: text.length > 0 }
    }
}
