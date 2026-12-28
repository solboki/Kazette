import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog
    title: qsTr("Settings")
    preferredWidth: 480
    padding: 20
    standardButtons: Kirigami.Dialog.Close

    ColumnLayout {
        spacing: 6

        Kirigami.Heading { text: qsTr("Article list"); level: 4 }
        QQC2.Switch { text: qsTr("Show thumbnails"); checked: front.prefs.thumbnails; onToggled: front.prefs.thumbnails = checked }
        QQC2.Switch { text: qsTr("Compact layout"); checked: front.prefs.compact; onToggled: front.prefs.compact = checked }
        QQC2.Switch { text: qsTr("Oldest first"); checked: front.prefs.oldestFirst; onToggled: front.prefs.oldestFirst = checked }

        Kirigami.Heading { text: qsTr("Updates"); level: 4; Layout.topMargin: 14 }
        RowLayout {
            QQC2.Label { text: qsTr("Automatic"); Layout.fillWidth: true }
            QQC2.ComboBox {
                textRole: "t"
                valueRole: "v"
                model: [{ t: qsTr("Never"), v: 0 }, { t: qsTr("Every 15 minutes"), v: 15 }, { t: qsTr("Every 30 minutes"), v: 30 },
                        { t: qsTr("Every hour"), v: 60 }, { t: qsTr("Every 3 hours"), v: 180 }]
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(front.autoUpdateMinutes))
                onActivated: front.autoUpdateMinutes = currentValue
            }
        }
        QQC2.Switch { text: qsTr("Refresh on startup"); checked: front.updateOnStartup; onToggled: front.updateOnStartup = checked }

        Kirigami.Heading { text: qsTr("Window"); level: 4; Layout.topMargin: 14 }
        QQC2.Switch { text: qsTr("Stay in the system tray when closed"); checked: front.trayEnabled; onToggled: front.trayEnabled = checked }

        Kirigami.Heading { text: qsTr("Language"); level: 4; Layout.topMargin: 14 }
        QQC2.ComboBox {
            Layout.fillWidth: true
            textRole: "name"
            valueRole: "code"
            model: [{ name: qsTr("System language"), code: "" }].concat(front.languages())
            Component.onCompleted: currentIndex = Math.max(0, indexOfValue(front.language))
            onActivated: { front.language = currentValue; restart.visible = true }
        }
        QQC2.Label { id: restart; visible: false; Layout.fillWidth: true; wrapMode: Text.Wrap; font.pixelSize: 12; text: qsTr("The new language is used the next time Kazette starts.") }

        QQC2.Button { Layout.topMargin: 14; text: qsTr("Advanced engine settings…"); icon.name: "configure"; onClicked: { dialog.close(); front.showEngineSettings() } }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            wrapMode: Text.Wrap
            font.pixelSize: 11
            opacity: 0.6
            text: qsTr("Kazette is built on the RSS Guard 5.3.1 engine by Martin Rotter. Free software, GPL 3 license.")
        }
    }
}
