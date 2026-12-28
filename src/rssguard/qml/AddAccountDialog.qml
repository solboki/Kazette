import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog
    property bool nextcloud: false
    title: nextcloud ? "Nextcloud News" : qsTr("Add an account")
    preferredWidth: nextcloud ? 440 : 680
    padding: 20
    standardButtons: Kirigami.Dialog.Cancel
    onAboutToShow: nextcloud = false

    ColumnLayout {
        ServiceList {
            visible: !dialog.nextcloud
            Layout.fillWidth: true
            onChosen: code => {
                if (code === "nextcloud") { dialog.nextcloud = true; form.begin() }
                else { dialog.close(); front.addAccount(code) }
            }
        }
        NextcloudForm {
            id: form
            visible: dialog.nextcloud
            Layout.fillWidth: true
            onConnected: dialog.close()
            onAdvanced: { dialog.close(); front.addAccount("nextcloud") }
        }
    }
}
