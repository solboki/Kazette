import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

QQC2.ApplicationWindow {
    id: window
    readonly property bool narrow: width < 760
    readonly property bool medium: width < 1040
    property bool focusMode: false
    property bool reading: false        // narrow window: the article covers the list
    property bool drawerOpen: false     // medium window: feeds slide over the list
    readonly property bool sidebarDocked: !medium && front.prefs.sidebarVisible && !focusMode
    readonly property bool typing: activeFocusItem instanceof TextInput || activeFocusItem instanceof TextEdit
    readonly property bool dialogOpen: addFeed.visible || addAccount.visible || settings.visible || keys.visible || about.visible
    readonly property bool canUseKeys: front.hasAccounts && !typing && !dialogOpen && !reader.webMode

    width: front.prefs.windowWidth
    height: front.prefs.windowHeight
    minimumWidth: 420
    minimumHeight: 400
    visible: true
    visibility: front.prefs.maximized ? Window.Maximized : Window.AutomaticVisibility
    title: front.article.title ? front.article.title + " — Kazette" : "Kazette"
    color: Kirigami.Theme.backgroundColor

    // Hidden before the first account, nothing would ever bring the window back to mind.
    // Nearest position on a physical pixel. With a display scale such as 150 %, anything else blurs web pages.
    function snap(value) { return Math.round(value * Screen.devicePixelRatio) / Screen.devicePixelRatio }

    onClosing: { discover.close(); signIn.close(); if (!front.hasAccounts || !front.hidesOnClose()) front.quit() }
    onVisibilityChanged: state => { if (state === Window.Maximized || state === Window.Windowed) front.prefs.maximized = state === Window.Maximized }
    onWidthChanged: saver.restart()
    onHeightChanged: saver.restart()
    Timer {
        id: saver
        interval: 600
        onTriggered: if (window.visibility === Window.Windowed) { front.prefs.windowWidth = window.width; front.prefs.windowHeight = window.height }
    }

    function toggleSidebar() {
        if (medium) drawerOpen = !drawerOpen
        else front.prefs.sidebarVisible = !front.prefs.sidebarVisible
    }

    Item {
        anchors.fill: parent
        visible: front.hasAccounts

        Sidebar {
            id: sidebar
            z: window.medium ? 3 : 0
            width: front.prefs.sidebarWidth
            height: parent.height
            x: window.sidebarDocked || (window.medium && window.drawerOpen) ? 0 : -width
            visible: x > -width
            Behavior on x { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
            onAddFeedRequested: addFeed.open()
            onSettingsRequested: settings.open()
            onAddAccountRequested: addAccount.open()
            onDiscoverRequested: discover.open()
            onAboutRequested: about.open()
            onChosen: window.drawerOpen = false
        }
        MouseArea {
            z: 2
            anchors.fill: parent
            visible: window.medium && window.drawerOpen
            onClicked: window.drawerOpen = false
            Rectangle { anchors.fill: parent; color: "black"; opacity: 0.3 }
        }

        ArticlePane {
            id: pane
            readonly property real docked: Math.max(0, sidebar.x + sidebar.width) * (window.medium ? 0 : 1)
            x: window.snap(docked)
            width: window.narrow ? parent.width : window.snap(front.prefs.listWidth)
            height: parent.height
            visible: window.narrow ? !window.reading : !window.focusMode
            sidebarShown: window.sidebarDocked
            onToggleSidebar: window.toggleSidebar()
            onOpened: window.reading = true
        }

        Reader {
            id: reader
            x: window.narrow || window.focusMode ? 0 : window.snap(pane.x + pane.width)
            width: parent.width - x
            height: parent.height
            visible: !window.narrow || window.reading
            narrow: window.narrow
            focusMode: window.focusMode
            onPrevious: pane.step(-1)
            onNext: pane.step(1)
            onToggleFocusMode: window.focusMode = !window.focusMode
            onBack: window.reading = false
            onSignInRequested: signIn.open(front.article.url)
        }

        ColumnGrip {
            visible: window.sidebarDocked && sidebar.x === 0
            x: pane.x
            onMoved: position => front.prefs.sidebarWidth = Math.round(Math.max(180, Math.min(420, position)))
        }
        ColumnGrip {
            visible: pane.visible && !window.narrow
            x: reader.x
            onMoved: position => front.prefs.listWidth = Math.round(Math.max(270, Math.min(620, position - pane.x)))
        }
    }

    Welcome { id: welcome; anchors.fill: parent; visible: !front.hasAccounts }

    Discover { id: discover }
    SignIn { id: signIn }
    PageFetcher { id: fetcher }

    // Short message, with a way back when it makes sense.
    Rectangle {
        id: toast
        property bool canUndo: false
        z: 10
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height - (opacity > 0 ? 64 : 48)
        width: toastRow.implicitWidth + 32
        height: 42
        radius: 21
        opacity: 0
        visible: opacity > 0
        Kirigami.Theme.colorSet: Kirigami.Theme.Complementary
        Kirigami.Theme.inherit: false
        color: Kirigami.Theme.backgroundColor
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Behavior on y { NumberAnimation { duration: 160 } }
        Row {
            id: toastRow
            anchors.centerIn: parent
            spacing: 16
            QQC2.Label { id: toastText; color: Kirigami.Theme.textColor }
            QQC2.Label {
                visible: toast.canUndo
                text: qsTr("Undo")
                font.weight: Font.Bold
                color: Kirigami.Theme.highlightColor
                TapHandler { onTapped: { front.undoMarkRead(); toast.opacity = 0 } }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }
        Timer { id: toastTimer; onTriggered: toast.opacity = 0 }
    }
    Connections {
        target: front
        function onNotify(text, canUndo) {
            toastText.text = text
            toast.canUndo = canUndo
            toast.opacity = 1
            toastTimer.interval = canUndo ? 7000 : 3000
            toastTimer.restart()
        }
        function onDiscoverSuggested() { discover.open() }
        function onSelectionChanged() { window.reading = false }
        // The hidden welcome page must not keep the keyboard.
        function onAccountsChanged() { if (front.hasAccounts && window.typing) pane.view.forceActiveFocus() }
    }

    AddFeedDialog { id: addFeed; onDiscoverRequested: discover.open() }
    AboutDialog { id: about }
    AddAccountDialog { id: addAccount }
    SettingsDialog { id: settings }
    Kirigami.Dialog {
        id: keys
        title: qsTr("Keyboard shortcuts")
        padding: 20
        standardButtons: Kirigami.Dialog.Close
        GridLayout {
            columns: 2
            columnSpacing: 28
            rowSpacing: 7
            Repeater {
                model: [qsTr("Space"), qsTr("Scroll down, then next article"), "J / K", qsTr("Next / previous article"),
                        "N", qsTr("Next unread"), "S", qsTr("Favorite"), "M", qsTr("Read / unread"), "T", qsTr("Full text"),
                        "O", qsTr("Open in browser"), "C", qsTr("Copy link"), "F", qsTr("Focus mode"),
                        "B", qsTr("Show or hide feeds"), "U", qsTr("Unread only"), qsTr("Shift+A"), qsTr("Mark all as read"),
                        "Ctrl+F", qsTr("Search"), "Ctrl+N", qsTr("Subscribe"), "D", qsTr("Discover feeds"), "F5", qsTr("Refresh")]
                delegate: QQC2.Label { required property string modelData; required property int index; text: modelData; font.weight: index % 2 ? Font.Normal : Font.DemiBold }
            }
        }
    }

    component Key: Shortcut { enabled: window.canUseKeys }
    Key { sequences: ["J", "Down"]; onActivated: pane.step(1) }
    Key { sequences: ["K", "Up"]; onActivated: pane.step(-1) }
    Key { sequence: "Space"; onActivated: reader.hasArticle ? reader.pageDown() : pane.nextUnread() }
    Key { sequence: "Shift+Space"; onActivated: reader.pageUp() }
    Key { sequence: "N"; onActivated: if (!pane.nextUnread()) front.notify(qsTr("Nothing left to read in this list"), false) }
    Key { sequence: "S"; enabled: window.canUseKeys && reader.hasArticle; onActivated: front.toggleStar(front.article.id) }
    Key { sequence: "M"; enabled: window.canUseKeys && reader.hasArticle; onActivated: front.toggleRead(front.article.id) }
    Key { sequence: "T"; enabled: window.canUseKeys && reader.hasLink; onActivated: front.toggleFullText() }
    Key { sequences: ["O", "Return"]; enabled: window.canUseKeys && reader.hasLink; onActivated: front.openExternally(front.article.url) }
    Key { sequence: "C"; enabled: window.canUseKeys && reader.hasLink; onActivated: front.copy(front.article.url) }
    Key { sequence: "F"; enabled: window.canUseKeys && reader.hasArticle; onActivated: window.focusMode = !window.focusMode }
    Key { sequence: "B"; onActivated: window.toggleSidebar() }
    Key { sequence: "U"; onActivated: front.prefs.unreadOnly = !front.prefs.unreadOnly }
    Key { sequence: "D"; onActivated: { window.drawerOpen = false; discover.open() } }
    Key { sequence: "Shift+A"; onActivated: front.markListRead() }
    Shortcut { sequence: "Escape"; enabled: !window.dialogOpen && !window.typing
        onActivated: { if (window.drawerOpen) window.drawerOpen = false; else if (reader.webMode) reader.webMode = false; else if (window.focusMode) window.focusMode = false; else window.reading = false } }
    Shortcut { sequences: [StandardKey.Find]; enabled: front.hasAccounts && !window.dialogOpen; onActivated: { window.focusMode = false; window.reading = false; pane.focusSearch() } }
    Shortcut { sequences: [StandardKey.Refresh]; enabled: front.hasAccounts; onActivated: front.refresh() }
    Shortcut { sequences: [StandardKey.New]; enabled: front.hasAccounts && !window.dialogOpen; onActivated: addFeed.open() }
    Shortcut { sequences: [StandardKey.Quit]; onActivated: front.quit() }
    Shortcut { sequence: "F1"; onActivated: keys.open() }
}
