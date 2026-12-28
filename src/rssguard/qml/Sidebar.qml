import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    signal addFeedRequested()
    signal settingsRequested()
    signal chosen()

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            Layout.leftMargin: 18
            Layout.rightMargin: 8
            spacing: 0
            QQC2.Label {
                Layout.fillWidth: true
                text: "Kazette"
                font.weight: Font.Bold
                font.pixelSize: 17
                elide: Text.ElideRight
            }
            IconButton {
                icon.name: "list-add"
                tip: qsTr("S'abonner à un flux (Ctrl+N)")
                onClicked: root.addFeedRequested()
            }
            IconButton {
                icon.name: "application-menu"
                tip: qsTr("Menu")
                onClicked: mainMenu.popup(this, 0, height + 4)
            }
        }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: front.sidebar
            leftMargin: 8
            rightMargin: 8
            bottomMargin: 12
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            QQC2.ScrollBar.vertical: ThinScrollBar {}

            delegate: Item {
                id: row
                required property string key
                required property string type
                required property string title
                required property int unread
                required property int depth
                required property bool expanded
                required property string iconUrl
                required property string error
                required property bool fetching

                readonly property bool isHeader: type === "header"
                readonly property bool foldable: type === "folder" || type === "account"
                readonly property bool selected: !isHeader && type !== "account" && front.selectedKey === key

                width: ListView.view.width - 16
                height: isHeader ? 38 : 34

                QQC2.Label {
                    visible: row.isHeader
                    anchors { left: parent.left; leftMargin: 10; bottom: parent.bottom; bottomMargin: 6 }
                    text: row.title
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    opacity: 0.55
                }

                Rectangle {
                    visible: !row.isHeader
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: 1
                    radius: 8
                    color: row.selected ? Qt.alpha(Kirigami.Theme.highlightColor, 0.18)
                                        : Qt.alpha(Kirigami.Theme.textColor, mouse.containsMouse ? 0.06 : 0)

                    MouseArea {
                        id: mouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: event => {
                            if (event.button === Qt.RightButton) {
                                itemMenu.key = row.key
                                itemMenu.type = row.type
                                itemMenu.itemTitle = row.title
                                itemMenu.popup()
                            } else if (row.type === "account") {
                                front.sidebar.toggle(row.key)
                            } else {
                                front.select(row.key)
                                root.chosen()
                            }
                        }
                        onDoubleClicked: if (row.type === "folder") front.sidebar.toggle(row.key)
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8 + row.depth * 16
                        anchors.rightMargin: 10
                        spacing: 9

                        Item {
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18

                            Glyph {
                                visible: row.type !== "feed"
                                anchors.fill: parent
                                anchors.margins: row.foldable ? 1 : 0
                                name: row.foldable ? (row.expanded ? "arrow-down" : "arrow-right")
                                                     : ({ all: "view-list-text", unread: "mail-unread",
                                                          starred: "starred-symbolic", label: "tag" })[row.type] ?? "folder"
                                color: row.selected ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                                opacity: row.foldable ? 0.6 : 0.85
                                MouseArea {
                                    enabled: row.foldable
                                    anchors.fill: parent
                                    anchors.margins: -7
                                    onClicked: front.sidebar.toggle(row.key)
                                }
                            }
                            FeedBadge {
                                visible: row.type === "feed"
                                anchors.fill: parent
                                name: row.title
                                iconUrl: row.iconUrl
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: row.title
                            elide: Text.ElideRight
                            font.weight: row.type === "folder" || row.type === "account" ? Font.DemiBold : Font.Normal
                            opacity: row.type === "feed" && row.unread === 0 && !row.selected ? 0.65 : 1
                        }
                        Kirigami.Icon {
                            visible: row.error.length > 0
                            Layout.preferredWidth: 15
                            Layout.preferredHeight: 15
                            source: "data-warning"
                            HoverHandler { id: errorHover }
                            QQC2.ToolTip.visible: errorHover.hovered
                            QQC2.ToolTip.text: row.error
                        }
                        QQC2.Label {
                            visible: row.unread > 0
                            text: row.unread > 9999 ? "9999+" : row.unread
                            font.pixelSize: 12
                            font.features: ({ "tnum": 1 })
                            opacity: 0.6
                        }
                    }
                }
            }
        }

        // Progress of the update, only while it runs.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 14
                spacing: 6
                IconButton {
                    icon.name: front.busy ? "process-stop" : "view-refresh"
                    enabled: front.hasAccounts
                    tip: front.busy ? qsTr("Arrêter") : qsTr("Actualiser (F5)")
                    onClicked: front.busy ? front.stopRefresh() : front.refresh()
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    visible: front.busy
                    text: qsTr("Actualisation…")
                    font.pixelSize: 12
                    opacity: 0.65
                    elide: Text.ElideRight
                }
                Item { Layout.fillWidth: true; visible: !front.busy }
            }
            Rectangle {
                visible: front.busy
                anchors.top: parent.top
                height: 2
                width: parent.width * Math.max(0.04, front.progress)
                color: Kirigami.Theme.highlightColor
                Behavior on width { NumberAnimation { duration: 200 } }
            }
        }
    }

    QQC2.Menu {
        id: mainMenu
        QQC2.MenuItem { text: qsTr("S'abonner à un flux…"); icon.name: "list-add"; onTriggered: root.addFeedRequested() }
        QQC2.MenuItem { text: qsTr("Relire la liste des abonnements"); icon.name: "folder-sync"; onTriggered: front.syncSubscriptions() }
        QQC2.MenuItem { text: qsTr("Ajouter un autre compte…"); icon.name: "list-add-user"; onTriggered: front.addOtherAccount() }
        QQC2.MenuSeparator {}
        QQC2.MenuItem {
            text: qsTr("Masquer les flux sans nouveauté")
            checkable: true
            checked: front.prefs.sidebarOnlyUnread
            onTriggered: front.prefs.sidebarOnlyUnread = checked
        }
        QQC2.MenuItem { text: qsTr("Réglages…"); icon.name: "configure"; onTriggered: root.settingsRequested() }
        QQC2.MenuItem { text: qsTr("Fenêtre classique"); icon.name: "window"; onTriggered: front.showClassicWindow() }
        QQC2.MenuSeparator {}
        QQC2.MenuItem { text: qsTr("Quitter"); icon.name: "application-exit"; onTriggered: front.quit() }
    }

    QQC2.Menu {
        id: itemMenu
        property string key
        property string type
        property string itemTitle
        readonly property bool isAccount: type === "account" || type === "all"
        QQC2.MenuItem { text: qsTr("Actualiser"); icon.name: "view-refresh"; onTriggered: front.refreshItem(itemMenu.key) }
        QQC2.MenuItem { text: qsTr("Tout marquer comme lu"); icon.name: "mail-mark-read"; onTriggered: front.markItemRead(itemMenu.key) }
        QQC2.MenuSeparator {}
        QQC2.MenuItem {
            text: itemMenu.isAccount ? qsTr("Modifier le compte…") : qsTr("Propriétés…")
            icon.name: "document-edit"
            enabled: itemMenu.isAccount || itemMenu.type === "feed"
            onTriggered: front.editItem(itemMenu.key)
        }
        QQC2.MenuItem {
            text: itemMenu.isAccount ? qsTr("Retirer le compte…") : qsTr("Se désabonner…")
            icon.name: "edit-delete"
            enabled: itemMenu.isAccount || itemMenu.type === "feed"
            onTriggered: { removal.key = itemMenu.key; removal.account = itemMenu.isAccount; removal.name = itemMenu.itemTitle; removal.open() }
        }
    }

    Kirigami.PromptDialog {
        id: removal
        property string key
        property string name
        property bool account
        parent: QQC2.Overlay.overlay
        title: account ? qsTr("Retirer ce compte ?") : qsTr("Se désabonner ?")
        subtitle: account ? qsTr("Les articles enregistrés sur cet ordinateur seront effacés. Rien ne change sur le serveur.")
                          : qsTr("« %1 » sera aussi retiré de votre compte en ligne.").arg(name)
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: Kirigami.Action {
            text: removal.account ? qsTr("Retirer") : qsTr("Se désabonner")
            icon.name: "edit-delete"
            onTriggered: { removal.close(); front.removeItem(removal.key) }
        }
    }
}
