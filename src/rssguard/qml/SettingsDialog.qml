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

        Kirigami.Heading { text: qsTr("Notifications"); level: 4; Layout.topMargin: 14 }
        QQC2.Switch { id: all; text: qsTr("Notify when Kazette is not in use"); checked: front.notifications; onToggled: front.notifications = checked }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 26
            enabled: all.checked
            opacity: enabled ? 1 : 0.5
            spacing: 6
            QQC2.Switch { text: qsTr("New articles"); checked: front.notifier.articles; onToggled: front.notifier.articles = checked }
            QQC2.Switch { text: qsTr("Sign-in and refresh problems"); checked: front.notifier.problems; onToggled: front.notifier.problems = checked }
            QQC2.Switch { id: sound; text: qsTr("Play a sound for new articles"); checked: front.notifier.sound; onToggled: front.notifier.sound = checked }
            RowLayout {
                Layout.fillWidth: true
                enabled: sound.checked
                QQC2.ComboBox {
                    id: sounds
                    Layout.fillWidth: true
                    textRole: "name"
                    valueRole: "path"
                    function fill() {
                        model = front.notifier.sounds().concat([{ name: qsTr("Choose a file…"), path: "" }])
                        currentIndex = Math.max(0, indexOfValue(front.notifier.soundPath))
                    }
                    Component.onCompleted: fill()
                    onActivated: {
                        if (currentValue === "") { front.notifier.chooseSound(); fill() }
                        else { front.notifier.soundPath = currentValue; front.notifier.playSound() }
                    }
                    Connections { target: front.notifier; function onChanged() { if (sounds.currentValue !== front.notifier.soundPath) sounds.fill() } }
                }
                IconButton { icon.name: "media-playback-start"; tip: qsTr("Listen"); onClicked: front.notifier.playSound() }
            }
            RowLayout {
                Layout.fillWidth: true
                enabled: sound.checked
                Glyph { name: "player-volume"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; opacity: 0.7 }
                QQC2.Slider {
                    Layout.fillWidth: true
                    from: 0; to: 100
                    value: front.notifier.volume
                    Accessible.name: qsTr("Volume")
                    onMoved: front.notifier.volume = Math.round(value / 5) * 5
                    onPressedChanged: if (!pressed) front.notifier.playSound()
                }
                QQC2.Label { text: front.notifier.volume + " %"; Layout.preferredWidth: 44; horizontalAlignment: Text.AlignRight }
            }
            QQC2.Button { text: qsTr("Show an example"); onClicked: front.notifier.test() }
        }

        Kirigami.Heading { text: qsTr("System tray"); level: 4; Layout.topMargin: 14 }
        RowLayout {
            QQC2.Label { text: qsTr("Show an icon"); Layout.fillWidth: true }
            QQC2.ComboBox {
                id: tray
                Layout.preferredWidth: 260
                textRole: "t"
                valueRole: "v"
                model: [{ t: qsTr("While there are unread articles"), v: "unread" }, { t: qsTr("When new articles arrive"), v: "new" }, { t: qsTr("Never"), v: "never" }]
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(front.prefs.trayMode))
                onActivated: front.prefs.trayMode = currentValue
            }
        }
        RowLayout {
            enabled: front.prefs.trayMode !== "never"
            opacity: enabled ? 1 : 0.5
            QQC2.Label { text: qsTr("Icon color"); Layout.fillWidth: true }
            QQC2.ComboBox {
                Layout.preferredWidth: 260
                textRole: "t"
                valueRole: "v"
                model: [{ t: qsTr("Automatic"), v: "auto" }, { t: qsTr("White"), v: "white" }, { t: qsTr("Black"), v: "black" }]
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(front.prefs.trayColor))
                onActivated: front.prefs.trayColor = currentValue
            }
        }

        Kirigami.Heading { text: qsTr("Sites with a subscription"); level: 4; Layout.topMargin: 14 }
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: 12
            opacity: 0.65
            text: qsTr("Open an article and click the padlock to sign in to its site. The full text of its articles is then shown automatically.")
        }
        Repeater {
            model: front.prefs.sites
            delegate: RowLayout {
                required property string modelData
                Layout.fillWidth: true
                QQC2.Label { text: parent.modelData; Layout.fillWidth: true; elide: Text.ElideRight }
                QQC2.Button { text: qsTr("Sign out"); onClicked: front.disconnectSite(parent.modelData) }
            }
        }

        Kirigami.Heading { text: qsTr("Window"); level: 4; Layout.topMargin: 14 }
        QQC2.Switch { text: qsTr("Keep running when the window is closed"); checked: front.prefs.background; onToggled: front.prefs.background = checked }
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            font.pixelSize: 12
            opacity: 0.65
            text: qsTr("Feeds are still refreshed. Launch Kazette again to bring the window back, press Ctrl+Q to really quit.")
        }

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
    }
}
