import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog
    title: qsTr("Réglages")
    preferredWidth: 480
    padding: 20
    standardButtons: Kirigami.Dialog.Close

    ColumnLayout {
        spacing: 6

        Kirigami.Heading { text: qsTr("Liste des articles"); level: 4 }
        QQC2.Switch { text: qsTr("Afficher les vignettes"); checked: front.prefs.thumbnails; onToggled: front.prefs.thumbnails = checked }
        QQC2.Switch { text: qsTr("Présentation compacte"); checked: front.prefs.compact; onToggled: front.prefs.compact = checked }
        QQC2.Switch { text: qsTr("Les plus anciens d'abord"); checked: front.prefs.oldestFirst; onToggled: front.prefs.oldestFirst = checked }

        Kirigami.Heading { text: qsTr("Actualisation"); level: 4; Layout.topMargin: 14 }
        RowLayout {
            QQC2.Label { text: qsTr("Automatique"); Layout.fillWidth: true }
            QQC2.ComboBox {
                textRole: "t"
                valueRole: "v"
                model: [{ t: qsTr("Jamais"), v: 0 }, { t: qsTr("Toutes les 15 minutes"), v: 15 }, { t: qsTr("Toutes les 30 minutes"), v: 30 },
                        { t: qsTr("Toutes les heures"), v: 60 }, { t: qsTr("Toutes les 3 heures"), v: 180 }]
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(front.autoUpdateMinutes))
                onActivated: front.autoUpdateMinutes = currentValue
            }
        }
        QQC2.Switch { text: qsTr("Actualiser au démarrage"); checked: front.updateOnStartup; onToggled: front.updateOnStartup = checked }

        Kirigami.Heading { text: qsTr("Fenêtre"); level: 4; Layout.topMargin: 14 }
        QQC2.Switch { text: qsTr("Rester dans la boîte à miniatures une fois fermée"); checked: front.trayEnabled; onToggled: front.trayEnabled = checked }

        QQC2.Button { Layout.topMargin: 14; text: qsTr("Réglages avancés du moteur…"); icon.name: "configure"; onClicked: { dialog.close(); front.showEngineSettings() } }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            wrapMode: Text.Wrap
            font.pixelSize: 11
            opacity: 0.6
            text: qsTr("Kazette repose sur le moteur de RSS Guard 5.3.1, de Martin Rotter. Logiciel libre, licence GPL 3.")
        }
    }
}
