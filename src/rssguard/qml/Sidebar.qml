import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    signal addFeedRequested()
    signal settingsRequested()
    signal addAccountRequested()
    signal discoverRequested()
    signal aboutRequested()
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
                tip: qsTr("Subscribe to a feed (Ctrl+N)")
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
                readonly property bool subscription: type === "feed" || foldable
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
                        anchors.rightMargin: 7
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
                            // Feeds and folders with something new stand out, the others step back.
                            font.weight: row.unread > 0 && row.subscription ? Font.Bold : Font.Normal
                            opacity: row.subscription && row.unread === 0 && !row.selected ? 0.55 : 1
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
                        CountBadge {
                            count: row.unread
                            strong: row.type === "folder" || row.type === "account"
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
                    tip: front.busy ? qsTr("Stop") : qsTr("Refresh (F5)")
                    onClicked: front.busy ? front.stopRefresh() : front.refresh()
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    visible: front.busy
                    text: qsTr("Refreshing…")
                    font.pixelSize: 12
                    opacity: 0.65
                    elide: Text.ElideRight
                }
                Item { Layout.fillWidth: true; visible: !front.busy }
                IconButton { Layout.rightMargin: -6; icon.name: "compass"; tip: qsTr("Discover feeds (D)"); onClicked: root.discoverRequested() }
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
        property bool canAddFolder: false
        onAboutToShow: canAddFolder = front.canAddFolder()
        QQC2.MenuItem { text: qsTr("Subscribe to a feed…"); icon.name: "list-add"; onTriggered: root.addFeedRequested() }
        QQC2.MenuItem { text: qsTr("Discover feeds…"); icon.name: "compass"; onTriggered: root.discoverRequested() }
        QQC2.MenuItem { text: qsTr("Reload the subscription list"); icon.name: "folder-sync"; onTriggered: front.syncSubscriptions() }
        QQC2.MenuItem { text: qsTr("Add another account…"); icon.name: "list-add-user"; onTriggered: root.addAccountRequested() }
        QQC2.MenuItem { text: qsTr("New folder…"); icon.name: "folder-new"; enabled: mainMenu.canAddFolder; onTriggered: front.addFolder() }
        QQC2.MenuSeparator {}
        QQC2.MenuItem {
            text: qsTr("Hide feeds with nothing new")
            checkable: true
            checked: front.prefs.sidebarOnlyUnread
            onTriggered: front.prefs.sidebarOnlyUnread = checked
        }
        QQC2.MenuItem { text: qsTr("Settings…"); icon.name: "configure"; onTriggered: root.settingsRequested() }
        QQC2.MenuItem { text: qsTr("Classic window"); icon.name: "window"; onTriggered: front.showClassicWindow() }
        QQC2.MenuItem { text: qsTr("About Kazette"); icon.name: "help-about"; onTriggered: root.aboutRequested() }
        QQC2.MenuSeparator {}
        QQC2.MenuItem { text: qsTr("Quit"); icon.name: "application-exit"; onTriggered: front.quit() }
    }

    QQC2.Menu {
        id: itemMenu
        property string key
        property string type
        property string itemTitle
        property bool canEdit: false
        property bool canRemove: false
        onAboutToShow: { canEdit = front.canEdit(key); canRemove = front.canRemove(key) }
        readonly property bool isAccount: type === "account" || type === "all"
        QQC2.MenuItem { text: qsTr("Refresh"); icon.name: "view-refresh"; onTriggered: front.refreshItem(itemMenu.key) }
        QQC2.MenuItem { text: qsTr("Mark all as read"); icon.name: "mail-mark-read"; onTriggered: front.markItemRead(itemMenu.key) }
        QQC2.MenuSeparator {}
        QQC2.MenuItem {
            text: itemMenu.isAccount ? qsTr("Edit account…") : qsTr("Properties…")
            icon.name: "document-edit"
            enabled: itemMenu.canEdit
            onTriggered: front.editItem(itemMenu.key)
        }
        QQC2.MenuItem {
            text: itemMenu.isAccount ? qsTr("Remove account…") : itemMenu.type === "folder" ? qsTr("Remove folder…") : qsTr("Unsubscribe…")
            icon.name: "edit-delete"
            enabled: itemMenu.canRemove
            onTriggered: { removal.key = itemMenu.key; removal.account = itemMenu.isAccount; removal.folder = itemMenu.type === "folder"; removal.name = itemMenu.itemTitle; removal.open() }
        }
    }

    Kirigami.PromptDialog {
        id: removal
        property string key
        property string name
        property bool account
        property bool folder
        parent: QQC2.Overlay.overlay
        title: account ? qsTr("Remove this account?") : folder ? qsTr("Remove this folder and its feeds?") : qsTr("Unsubscribe?")
        subtitle: account ? qsTr("Its feeds and articles saved on this computer will be erased. Nothing changes on the online service, if there is one.")
                          : qsTr("“%1” will be removed from this account.").arg(name)
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: Kirigami.Action {
            text: removal.account || removal.folder ? qsTr("Remove") : qsTr("Unsubscribe")
            icon.name: "edit-delete"
            onTriggered: { removal.close(); front.removeItem(removal.key) }
        }
    }
}
