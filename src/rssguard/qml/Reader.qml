import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtWebEngine
import org.kde.kirigami as Kirigami

Rectangle {
    id: root
    property alias page: web
    property bool webMode: false
    property bool focusMode: false
    property bool narrow: false
    readonly property bool hasArticle: front.article.id !== undefined
    readonly property bool hasLink: hasArticle && String(front.article.url).startsWith("http")
    signal previous()
    signal next()
    signal toggleFocusMode()
    signal back()
    signal signInRequested()

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false
    color: Kirigami.Theme.backgroundColor

    readonly property string pageStyle: {
        const p = front.prefs
        const serif = '"Source Serif 4","Literata","Noto Serif",Georgia,serif'
        const sans = '"Inter","Noto Sans",system-ui,sans-serif'
        const vars = { "--texte": String(Kirigami.Theme.textColor), "--fond": String(Kirigami.Theme.backgroundColor),
                       "--lien": String(Kirigami.Theme.linkColor), "--taille": p.fontSize + "px",
                       "--largeur": p.lineWidth + "px", "--police": p.fontFamily === "serif" ? serif : sans }
        const dark = Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Dark
        let css = "color-scheme:" + (dark ? "dark" : "light")
        for (const key in vars) css += ";" + key + ":" + vars[key]
        return css
    }
    // The next pages get the style from the start, the current one is updated in place.
    onPageStyleChanged: {
        front.readerStyle = pageStyle
        if (hasArticle) web.runJavaScript("document.documentElement.style.cssText=" + JSON.stringify(pageStyle), WebEngineScript.ApplicationWorld)
    }
    Component.onCompleted: front.readerStyle = pageStyle

    // Goes down one screen; opens the next article from the bottom.
    function pageDown() {
        web.runJavaScript("(function(){const e=document.documentElement;const end=e.scrollTop+e.clientHeight>=e.scrollHeight-4;"
            + "if(!end)window.scrollBy({top:e.clientHeight*0.88,behavior:'smooth'});return end})()",
            WebEngineScript.ApplicationWorld, end => { if (end) root.next() })
    }
    function pageUp() { web.runJavaScript("window.scrollBy({top:-innerHeight*0.88,behavior:'smooth'})", WebEngineScript.ApplicationWorld) }

    Connections {
        target: front
        function onReaderUrlChanged() {
            root.webMode = false
            web.url = String(front.readerUrl).length > 0 ? front.readerUrl : "about:blank"
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: root.hasArticle

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            spacing: 2

            IconButton { visible: root.narrow; icon.name: "go-previous"; tip: qsTr("Back to the list"); onClicked: root.back() }
            IconButton { icon.name: "go-up"; tip: qsTr("Previous article (K)"); onClicked: root.previous() }
            IconButton { icon.name: "go-down"; tip: qsTr("Next article (J)"); onClicked: root.next() }
            CountBadge {
                visible: count > 0 && root.width > 640
                count: front.articles.unread
                text: qsTr("%n unread", "", count)
                Layout.leftMargin: 6
            }
            Item { Layout.fillWidth: true }

            // Reading / original page switch.
            Rectangle {
                visible: root.hasLink
                Layout.preferredHeight: 32
                Layout.preferredWidth: modes.implicitWidth + 6
                radius: 9
                color: Qt.alpha(Kirigami.Theme.textColor, 0.07)
                Row {
                    id: modes
                    anchors.centerIn: parent
                    Repeater {
                        model: [{ t: qsTr("Reader"), w: false }, { t: qsTr("Web page"), w: true }]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool on: root.webMode === modelData.w
                            width: modeLabel.implicitWidth + 24
                            height: 26
                            radius: 7
                            color: on ? Kirigami.Theme.backgroundColor : "transparent"
                            QQC2.Label { id: modeLabel; anchors.centerIn: parent; text: parent.modelData.t; font.pixelSize: 12
                                font.weight: parent.on ? Font.DemiBold : Font.Normal; opacity: parent.on ? 1 : 0.65 }
                            TapHandler { onTapped: root.webMode = parent.modelData.w }
                        }
                    }
                }
            }
            Item { Layout.fillWidth: true }

            IconButton {
                visible: root.hasLink && !root.webMode
                icon.name: "view-list-text"
                enabled: !front.loadingFull
                active: front.article.full === true
                tip: front.article.full ? qsTr("Back to the feed content (T)") : qsTr("Get the full text (T)")
                onClicked: front.toggleFullText()
            }
            IconButton {
                id: siteButton
                visible: root.hasLink
                icon.name: front.article.connected ? "object-unlocked" : "object-locked"
                active: front.article.connected === true
                tip: front.article.connected ? qsTr("Signed in to %1").arg(front.article.site) : qsTr("Subscriber? Sign in to %1").arg(front.article.site ?? "")
                onClicked: front.article.connected ? siteMenu.popup(this, 0, height + 4) : root.signInRequested()
            }
            IconButton {
                icon.name: front.article.isStarred ? "starred-symbolic" : "non-starred-symbolic"
                active: front.article.isStarred === true
                activeColor: Kirigami.Theme.neutralTextColor
                tip: front.article.isStarred ? qsTr("Remove from favorites (S)") : qsTr("Add to favorites (S)")
                onClicked: front.toggleStar(front.article.id)
            }
            IconButton {
                icon.name: front.article.isRead ? "mail-mark-unread" : "mail-mark-read"
                tip: front.article.isRead ? qsTr("Mark as unread (M)") : qsTr("Mark as read (M)")
                onClicked: front.toggleRead(front.article.id)
            }
            IconButton { icon.name: "format-font-size-more"; tip: qsTr("Appearance"); onClicked: display.open(); id: displayButton }
            IconButton { visible: root.hasLink; icon.name: "internet-services"; tip: qsTr("Open in browser (O)"); onClicked: front.openExternally(front.article.url) }
            IconButton { visible: !root.narrow; icon.name: root.focusMode ? "view-restore" : "view-fullscreen"; active: root.focusMode; tip: qsTr("Focus mode (F)"); onClicked: root.toggleFocusMode() }
        }

        // Position in the article, or activity.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 2
            Rectangle {
                height: 2
                color: Kirigami.Theme.highlightColor
                width: root.webMode ? (webLoader.item && webLoader.item.loading ? parent.width * webLoader.item.loadProgress / 100 : 0)
                                    : parent.width * Math.min(1, web.scrollPosition.y / Math.max(1, web.contentsSize.height - web.height * 1))
                visible: root.webMode || web.contentsSize.height > web.height + 40
            }
        }

        Item {
            id: stage
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Web pages are pictures: they must start and end on physical pixels to stay sharp.
            readonly property real ratio: Screen.devicePixelRatio
            readonly property real pageY: Math.ceil(y * ratio) / ratio - y
            readonly property real pageWidth: Math.floor(width * ratio) / ratio
            readonly property real pageHeight: Math.floor((height - pageY) * ratio) / ratio

            WebEngineView {
                id: web
                y: stage.pageY
                width: stage.pageWidth
                height: stage.pageHeight
                visible: !root.webMode
                profile: front.readerProfile
                backgroundColor: Kirigami.Theme.backgroundColor
                settings.localContentCanAccessRemoteUrls: false
                settings.localContentCanAccessFileUrls: false
                settings.pluginsEnabled: false
                settings.javascriptCanOpenWindows: false
                settings.focusOnNavigationEnabled: false

                onNavigationRequested: request => {
                    const target = String(request.url)
                    if (target.startsWith("kazette:") || target === "about:blank") return
                    request.reject()
                    front.openExternally(target)
                }
                onNewWindowRequested: request => front.openExternally(String(request.requestedUrl))
                onLinkHovered: url => link.text = String(url)
                onContextMenuRequested: request => {
                    request.accepted = true
                    contextMenu.link = String(request.linkUrl)
                    contextMenu.image = String(request.mediaUrl)
                    contextMenu.selection = request.selectedText
                    contextMenu.popup()
                }
            }

            Loader {
                id: webLoader
                y: stage.pageY
                width: stage.pageWidth
                height: stage.pageHeight
                active: root.webMode && root.hasLink
                sourceComponent: WebEngineView {
                    profile: front.webProfile
                    url: front.article.url
                    backgroundColor: "white"
                    onNewWindowRequested: request => front.openExternally(String(request.requestedUrl))
                }
            }

            Rectangle {
                visible: front.loadingFull
                anchors.horizontalCenter: parent.horizontalCenter
                y: 14
                width: fullRow.implicitWidth + 28
                height: 36
                radius: 18
                color: Kirigami.Theme.backgroundColor
                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.15)
                Row {
                    id: fullRow
                    anchors.centerIn: parent
                    spacing: 8
                    QQC2.BusyIndicator { width: 20; height: 20; running: front.loadingFull; anchors.verticalCenter: parent.verticalCenter }
                    QQC2.Label { text: qsTr("Fetching the full text…"); anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 12 }
                }
            }

            Rectangle {
                id: link
                property string text
                visible: text.length > 0 && !root.webMode
                anchors { left: parent.left; bottom: parent.bottom; margins: 8 }
                width: Math.min(parent.width - 16, linkLabel.implicitWidth + 20)
                height: 26
                radius: 7
                color: Kirigami.Theme.backgroundColor
                border.color: Qt.alpha(Kirigami.Theme.textColor, 0.15)
                QQC2.Label { id: linkLabel; anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; verticalAlignment: Text.AlignVCenter
                    text: link.text; textFormat: Text.PlainText; font.pixelSize: 11; elide: Text.ElideMiddle }
            }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        visible: !root.hasArticle
        spacing: 14
        opacity: 0.5
        Glyph { Layout.alignment: Qt.AlignHCenter; name: "news-subscribe"; implicitWidth: 56; implicitHeight: 56 }
        QQC2.Label { Layout.alignment: Qt.AlignHCenter; text: qsTr("Choose an article") }
        QQC2.Label { Layout.alignment: Qt.AlignHCenter; visible: front.articles.unread > 0; text: qsTr("%n unread", "", front.articles.unread); font.weight: Font.Bold }
        QQC2.Label { Layout.alignment: Qt.AlignHCenter; text: qsTr("Space: read and go to the next one   ·   F1: shortcuts"); font.pixelSize: 12 }
    }

    QQC2.Menu {
        id: siteMenu
        QQC2.MenuItem { text: qsTr("Sign in again…"); icon.name: "object-unlocked"; onTriggered: root.signInRequested() }
        QQC2.MenuItem { text: qsTr("Sign out of %1").arg(front.article.site ?? ""); icon.name: "object-locked"; onTriggered: front.disconnectSite(front.article.site) }
    }

    QQC2.Menu {
        id: contextMenu
        property string link
        property string image
        property string selection
        QQC2.MenuItem { text: qsTr("Copy"); icon.name: "edit-copy"; enabled: contextMenu.selection.length > 0; onTriggered: front.copy(contextMenu.selection) }
        QQC2.MenuItem { text: qsTr("Open link"); icon.name: "internet-services"; enabled: contextMenu.link.length > 0; onTriggered: front.openExternally(contextMenu.link) }
        QQC2.MenuItem { text: qsTr("Copy link address"); icon.name: "edit-link"; enabled: contextMenu.link.length > 0; onTriggered: front.copy(contextMenu.link) }
        QQC2.MenuItem { text: qsTr("Open image"); icon.name: "view-preview"; enabled: contextMenu.image.length > 0; onTriggered: front.openExternally(contextMenu.image) }
    }

    QQC2.Popup {
        id: display
        parent: displayButton
        x: parent ? parent.width - width : 0
        y: 40
        padding: 16
        contentItem: ColumnLayout {
            spacing: 12
            RowLayout {
                QQC2.Label { text: qsTr("Size"); Layout.fillWidth: true }
                QQC2.ToolButton { icon.name: "format-font-size-less"; enabled: front.prefs.fontSize > 13; onClicked: front.prefs.fontSize-- }
                QQC2.Label { text: front.prefs.fontSize; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 26 }
                QQC2.ToolButton { icon.name: "format-font-size-more"; enabled: front.prefs.fontSize < 30; onClicked: front.prefs.fontSize++ }
            }
            RowLayout {
                QQC2.Label { text: qsTr("Width"); Layout.fillWidth: true }
                QQC2.Slider { from: 520; to: 1100; stepSize: 20; value: front.prefs.lineWidth; onMoved: front.prefs.lineWidth = value; Layout.preferredWidth: 150 }
            }
            RowLayout {
                QQC2.Label { text: qsTr("Font"); Layout.fillWidth: true }
                QQC2.Button { text: qsTr("Sans"); checkable: true; autoExclusive: true; checked: front.prefs.fontFamily !== "serif"; onClicked: front.prefs.fontFamily = "sans" }
                QQC2.Button { text: qsTr("Serif"); font.family: "Noto Serif"; checkable: true; autoExclusive: true; checked: front.prefs.fontFamily === "serif"; onClicked: front.prefs.fontFamily = "serif" }
            }
            Kirigami.Separator { Layout.fillWidth: true; visible: root.hasLink }
            QQC2.Switch {
                visible: root.hasLink
                text: qsTr("Always get the full text for this feed")
                checked: front.article.alwaysFull === true
                onClicked: front.toggleAlwaysFullText()
            }
        }
    }
}
