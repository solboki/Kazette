import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    property alias view: list
    property bool sidebarShown: true
    signal toggleSidebar()
    signal opened()

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    function focusSearch() { search.visible = true; search.forceActiveFocus(); search.selectAll() }

    function openRow(row) {
        if (row < 0 || row >= list.count) return
        list.currentIndex = row
        list.positionViewAtIndex(row, ListView.Contain)
        front.openRow(row)
        root.opened()
    }
    function step(delta) { openRow(list.currentIndex < 0 ? 0 : list.currentIndex + delta) }
    function nextUnread() {
        const row = front.articles.nextUnread(list.currentIndex)
        if (row >= 0) openRow(row)
        return row >= 0
    }

    Connections {
        target: front
        // The model was filled again: keep the article and the position of the reader.
        function onListReloaded(currentId) {
            const y = list.keepY
            list.currentIndex = currentId > 0 ? front.articles.rowForId(currentId) : -1
            list.forceLayout()
            if (list.currentIndex >= 0) list.positionViewAtIndex(list.currentIndex, ListView.Contain)
            else if (list.sameList) list.contentY = Math.min(y, Math.max(list.originY, list.contentHeight - list.height))
            list.sameList = true
        }
        function onSelectionChanged() { list.sameList = false; list.currentIndex = -1 }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            spacing: 0

            IconButton {
                icon.name: "sidebar-collapse-left"
                tip: root.sidebarShown ? qsTr("Hide feeds (B)") : qsTr("Show feeds (B)")
                onClicked: root.toggleSidebar()
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 6
                spacing: 0
                QQC2.Label {
                    Layout.fillWidth: true
                    text: front.selectedTitle
                    font.weight: Font.Bold
                    font.pixelSize: 15
                    elide: Text.ElideRight
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    text: front.articles.unread === 0 ? qsTr("All read") : qsTr("%n unread", "", front.articles.unread)
                    font.pixelSize: 11
                    opacity: 0.6
                    elide: Text.ElideRight
                }
            }
            IconButton {
                icon.name: "search"
                active: search.visible
                tip: qsTr("Search (Ctrl+F)")
                onClicked: search.visible ? search.dismiss() : root.focusSearch()
            }
            IconButton {
                icon.name: "view-filter"
                active: front.prefs.unreadOnly
                tip: front.prefs.unreadOnly ? qsTr("Show read articles too (U)") : qsTr("Unread only (U)")
                onClicked: front.prefs.unreadOnly = !front.prefs.unreadOnly
            }
            IconButton {
                icon.name: "mail-mark-read"
                enabled: front.articles.unread > 0
                tip: qsTr("Mark all as read (Shift+A)")
                onClicked: front.markListRead()
            }
        }

        QQC2.TextField {
            id: search
            visible: false
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 8
            placeholderText: qsTr("Search in this list")
            function dismiss() { text = ""; visible = false; front.searchText(""); list.forceActiveFocus() }
            onTextChanged: searchDelay.restart()
            Keys.onEscapePressed: dismiss()
            Keys.onReturnPressed: { list.forceActiveFocus(); root.openRow(0) }
            Timer { id: searchDelay; interval: 180; onTriggered: front.searchText(search.text) }
        }

        ListView {
            id: list
            property real keepY: 0
            property bool sameList: false
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: front.articles
            currentIndex: -1
            leftMargin: 8
            rightMargin: 8
            bottomMargin: 16
            boundsBehavior: Flickable.StopAtBounds
            highlightFollowsCurrentItem: false
            cacheBuffer: 600
            onContentYChanged: if (count > 0) keepY = contentY
            QQC2.ScrollBar.vertical: ThinScrollBar {}

            delegate: Item {
                id: card
                required property int index
                required property int articleId
                required property string title
                required property string excerpt
                required property url image
                required property string feedTitle
                required property string feedIcon
                required property string when
                required property bool isRead
                required property bool isStarred
                required property string url
                // Day group that starts with this article. Part of the card, so that the list always counts its height.
                required property string header
                readonly property bool current: front.article.id === articleId
                readonly property bool compact: front.prefs.compact

                width: ListView.view.width - 16
                height: headingHeight + content.implicitHeight + (compact ? 16 : 24)
                readonly property real headingHeight: heading.visible ? heading.implicitHeight : 0

                QQC2.Label {
                    id: heading
                    visible: text.length > 0
                    text: card.header
                    leftPadding: 10
                    topPadding: 12
                    bottomPadding: 6
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    opacity: 0.55
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: card.headingHeight + 1
                    anchors.bottomMargin: 1
                    radius: 10
                    color: card.current ? Qt.alpha(Kirigami.Theme.highlightColor, 0.16)
                                        : Qt.alpha(Kirigami.Theme.textColor, area.containsMouse ? 0.05 : 0)
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    anchors.topMargin: card.headingHeight
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
                    onClicked: event => {
                        if (event.button === Qt.RightButton) {
                            menu.articleId = card.articleId
                            menu.url = card.url
                            menu.isRead = card.isRead
                            menu.isStarred = card.isStarred
                            menu.popup()
                        } else if (event.button === Qt.MiddleButton) {
                            front.openExternally(card.url)
                        } else {
                            list.forceActiveFocus()
                            root.openRow(card.index)
                        }
                    }
                }

                RowLayout {
                    id: content
                    anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: card.headingHeight + (card.compact ? 8 : 12); leftMargin: 10; rightMargin: 12 }
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            FeedBadge {
                                Layout.preferredWidth: 15
                                Layout.preferredHeight: 15
                                name: card.feedTitle
                                iconUrl: card.feedIcon
                                opacity: card.isRead ? 0.55 : 1
                            }
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: card.feedTitle
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                opacity: 0.65
                            }
                            Glyph {
                                visible: card.isStarred
                                Layout.preferredWidth: 13
                                Layout.preferredHeight: 13
                                name: "starred-symbolic"
                                color: Kirigami.Theme.neutralTextColor
                            }
                            QQC2.Label { text: card.when; font.pixelSize: 12; opacity: 0.6 }
                            Rectangle {
                                visible: !card.isRead
                                Layout.preferredWidth: 7
                                Layout.preferredHeight: 7
                                radius: 4
                                color: Kirigami.Theme.highlightColor
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: card.title
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            maximumLineCount: card.compact ? 1 : 3
                            elide: Text.ElideRight
                            font.pixelSize: 14
                            font.weight: card.isRead ? Font.Normal : Font.DemiBold
                            lineHeight: 1.08
                            opacity: card.isRead ? 0.62 : 1
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            visible: !card.compact && text.length > 0
                            text: card.excerpt
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            font.pixelSize: 13
                            opacity: card.isRead ? 0.45 : 0.65
                        }
                    }

                    Item {
                        id: thumb
                        readonly property bool wanted: front.prefs.thumbnails && !card.compact && card.image.toString().length > 0
                        visible: wanted && picture.status !== Image.Error
                        Layout.preferredWidth: 76
                        Layout.preferredHeight: 76
                        Layout.alignment: Qt.AlignVCenter
                        Rectangle { anchors.fill: parent; radius: 8; color: Kirigami.Theme.textColor; opacity: 0.06 }
                        Image {
                            id: picture
                            anchors.fill: parent
                            source: thumb.wanted ? card.image : ""
                            asynchronous: true
                            sourceSize: Qt.size(228, 228)
                            fillMode: Image.PreserveAspectCrop
                            opacity: status === Image.Ready ? (card.isRead ? 0.6 : 1) : 0
                            Behavior on opacity { NumberAnimation { duration: 160 } }
                            layer.enabled: true
                            layer.effect: MultiEffect { maskEnabled: true; maskSource: thumbMask; maskThresholdMin: 0.5; maskSpreadAtMin: 1 }
                        }
                        Item {
                            id: thumbMask
                            anchors.fill: parent
                            visible: false
                            layer.enabled: true
                            Rectangle { anchors.fill: parent; radius: 8 }
                        }
                    }
                }
            }

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - 60
                visible: list.count === 0 && front.hasAccounts
                icon.name: search.text.length > 0 ? "search" : front.busy ? "view-refresh" : "checkmark"
                text: search.text.length > 0 ? qsTr("No results") : front.busy ? qsTr("Fetching articles…") : qsTr("You are up to date")
                explanation: search.text.length === 0 && !front.busy && front.prefs.unreadOnly ? qsTr("No unread articles here.") : ""
                helpfulAction: Kirigami.Action {
                    enabled: search.text.length === 0 && !front.busy && front.prefs.unreadOnly
                    text: qsTr("Show read articles")
                    onTriggered: front.prefs.unreadOnly = false
                }
            }
        }
    }

    QQC2.Menu {
        id: menu
        property int articleId
        property string url
        property bool isRead
        property bool isStarred
        QQC2.MenuItem { text: menu.isRead ? qsTr("Mark as unread") : qsTr("Mark as read"); icon.name: "mail-mark-read"; onTriggered: front.toggleRead(menu.articleId) }
        QQC2.MenuItem { text: menu.isStarred ? qsTr("Remove from favorites") : qsTr("Add to favorites"); icon.name: "starred-symbolic"; onTriggered: front.toggleStar(menu.articleId) }
        QQC2.MenuSeparator {}
        QQC2.MenuItem { text: qsTr("Open in browser"); icon.name: "internet-services"; enabled: menu.url.length > 0; onTriggered: front.openExternally(menu.url) }
        QQC2.MenuItem { text: qsTr("Copy link"); icon.name: "edit-copy"; enabled: menu.url.length > 0; onTriggered: front.copy(menu.url) }
    }
}
