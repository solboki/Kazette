import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Suggested feeds, by language and interest.
Rectangle {
    id: page
    property bool shown: false
    property var sections: []
    property string language
    readonly property var chosen: front.prefs.interests
    signal closed()

    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 140 } }
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    function open() {
        folder.model = front.folders()
        folder.currentIndex = 0
        language = front.prefs.discoverLanguage || front.discovery.defaultLanguage()
        languages.currentIndex = languages.indexOfValue(language)
        front.discovery.findSubscribed()
        fill()
        shown = true
        forceActiveFocus()
    }
    function close() { shown = false; closed() }
    function fill() { sections = front.discovery.sections(language, chosen); flick.contentY = 0 }
    function toggle(code) {
        front.prefs.interests = chosen.includes(code) ? chosen.filter(c => c !== code) : chosen.concat([code])
        fill()
    }

    // Nothing behind the page may react.
    MouseArea { anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.AllButtons; onWheel: event => event.accepted = true }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 56
        boundsBehavior: Flickable.StopAtBounds
        QQC2.ScrollBar.vertical: ThinScrollBar {}

        ColumnLayout {
            id: column
            x: (flick.width - width) / 2
            y: 20
            width: Math.min(1080, flick.width - 40)
            spacing: 14

            RowLayout {
                spacing: 10
                IconButton { icon.name: "go-previous"; tip: qsTr("Back (Esc)"); onClicked: page.close() }
                QQC2.Label { Layout.fillWidth: true; text: qsTr("Discover feeds"); font.pixelSize: 24; font.weight: Font.Bold; elide: Text.ElideRight }
            }
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                opacity: 0.7
                text: qsTr("Choose what interests you, then subscribe with one click.")
            }

            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: front.discovery.interests()
                    delegate: QQC2.AbstractButton {
                        id: chip
                        required property var modelData
                        readonly property bool on: page.chosen.includes(modelData.code)
                        implicitHeight: 34
                        implicitWidth: label.implicitWidth + 30
                        Accessible.name: modelData.name
                        Accessible.checkable: true
                        Accessible.checked: on
                        onClicked: page.toggle(modelData.code)
                        background: Rectangle {
                            radius: height / 2
                            color: chip.on ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, chip.hovered ? 0.12 : 0.07)
                            border.width: chip.visualFocus ? 2 : 0
                            border.color: Kirigami.Theme.focusColor
                        }
                        contentItem: QQC2.Label {
                            id: label
                            text: chip.modelData.name
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            color: chip.on ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: column.width < 620 ? 1 : 2
                columnSpacing: 24
                RowLayout {
                    Layout.fillWidth: true
                    QQC2.Label { text: qsTr("Language") }
                    QQC2.ComboBox {
                        id: languages
                        Layout.fillWidth: true
                        textRole: "name"
                        valueRole: "code"
                        model: front.discovery.languages()
                        onActivated: { page.language = currentValue; front.prefs.discoverLanguage = currentValue; page.fill() }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    QQC2.Label { text: qsTr("Add to") }
                    QQC2.ComboBox { id: folder; Layout.fillWidth: true; textRole: "title"; valueRole: "key" }
                }
            }

            QQC2.Label {
                visible: page.sections.length === 0
                Layout.fillWidth: true
                Layout.topMargin: 40
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                opacity: 0.7
                text: qsTr("No suggestion for these interests in this language.")
            }

            Repeater {
                model: page.sections
                delegate: ColumnLayout {
                    id: section
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.topMargin: 10
                    spacing: 10
                    QQC2.Label { text: section.modelData.name; font.pixelSize: 16; font.weight: Font.DemiBold }
                    GridLayout {
                        id: cards
                        Layout.fillWidth: true
                        columns: Math.max(1, Math.floor(column.width / 330))
                        columnSpacing: 10
                        rowSpacing: 10
                        uniformCellWidths: true
                        Repeater {
                            model: section.modelData.feeds
                            delegate: Rectangle {
                                id: card
                                required property var modelData
                                readonly property string state_: front.discovery.states[modelData.url] ?? ""
                                readonly property bool failed: state_.length > 0 && state_ !== "waiting" && state_ !== "done"
                                Layout.fillWidth: true
                                implicitHeight: 62
                                radius: 10
                                color: Qt.alpha(Kirigami.Theme.textColor, 0.05)
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 10
                                    spacing: 11
                                    FeedBadge { Layout.preferredWidth: 28; Layout.preferredHeight: 28; name: card.modelData.title; iconUrl: "" }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        QQC2.Label { Layout.fillWidth: true; text: card.modelData.title; font.weight: Font.DemiBold; elide: Text.ElideRight }
                                        QQC2.Label {
                                            Layout.fillWidth: true
                                            text: card.failed ? card.state_ : card.modelData.host
                                            textFormat: Text.PlainText
                                            color: card.failed ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                                            opacity: card.failed ? 1 : 0.6
                                            font.pixelSize: 12
                                            elide: Text.ElideRight
                                            HoverHandler { id: hostHover }
                                            QQC2.ToolTip.visible: hostHover.hovered && truncated
                                            QQC2.ToolTip.text: text
                                        }
                                    }
                                    Glyph {
                                        visible: card.state_ === "waiting"
                                        Layout.preferredWidth: 18
                                        Layout.preferredHeight: 18
                                        Layout.rightMargin: 8
                                        name: "view-refresh"
                                        opacity: 0.6
                                        RotationAnimator on rotation { running: card.state_ === "waiting"; from: 0; to: 360; duration: 1100; loops: Animation.Infinite }
                                    }
                                    Glyph { visible: card.state_ === "done"; Layout.preferredWidth: 20; Layout.preferredHeight: 20; Layout.rightMargin: 7; name: "dialog-ok-apply"; color: Kirigami.Theme.positiveTextColor; Accessible.name: qsTr("Subscribed") }
                                    IconButton {
                                        visible: card.state_ !== "waiting" && card.state_ !== "done"
                                        icon.name: "list-add"
                                        tip: qsTr("Subscribe")
                                        Accessible.name: qsTr("Subscribe") + " — " + card.modelData.title
                                        onClicked: front.discovery.subscribe(card.modelData.url, card.modelData.title, folder.currentValue ?? "")
                                    }
                                }
                            }
                        }
                        // Keeps the width of the cards when a row is not full.
                        Repeater {
                            model: Math.max(0, cards.columns - section.modelData.feeds.length)
                            delegate: Item { Layout.fillWidth: true }
                        }
                    }
                }
            }
        }
    }
}
