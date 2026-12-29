import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtWebEngine
import org.kde.kirigami as Kirigami

// Browser used to sign in to a site with a subscription. Its session is kept for the articles of that site.
QQC2.ApplicationWindow {
    id: page
    property string articleUrl
    property alias view: view
    title: qsTr("Sign in to %1").arg(front.siteOf(articleUrl)) + " — Kazette"
    width: 1000
    height: 800
    minimumWidth: 420
    minimumHeight: 400
    visible: false
    transientParent: null
    color: Kirigami.Theme.backgroundColor

    function open(url) {
        articleUrl = url
        view.url = url
        show()
        raise()
        requestActivate()
    }
    function finish() { front.connectSite(articleUrl); close() }
    onVisibleChanged: if (!visible) view.url = "about:blank"

    Shortcut { sequences: [StandardKey.Close]; onActivated: page.close() }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 8
            spacing: 6
            IconButton { icon.name: "go-previous"; tip: qsTr("Previous page"); enabled: view.canGoBack; onClicked: view.goBack() }
            IconButton { icon.name: view.loading ? "process-stop" : "view-refresh"; tip: view.loading ? qsTr("Stop") : qsTr("Reload"); onClicked: view.loading ? view.stop() : view.reload() }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 6
                spacing: 0
                // The real address, so that it is clear where a password goes.
                QQC2.Label { Layout.fillWidth: true; text: view.url.toString().replace(/^https:\/\//, "").split(/[?#]/)[0]; textFormat: Text.PlainText; elide: Text.ElideRight; font.weight: Font.DemiBold }
                QQC2.Label { Layout.fillWidth: true; text: qsTr("Sign in as usual, then confirm. Kazette keeps the session, not your password."); wrapMode: Text.Wrap; font.pixelSize: 12; opacity: 0.7 }
            }
            QQC2.Button { text: qsTr("I am signed in"); icon.name: "dialog-ok-apply"; highlighted: true; onClicked: page.finish() }
        }
        Rectangle { implicitHeight: 2; implicitWidth: parent.width * view.loadProgress / 100; color: Kirigami.Theme.highlightColor; opacity: view.loading ? 1 : 0 }
        PixelStage {
            Layout.fillWidth: true
            Layout.fillHeight: true
            WebEngineView {
                id: view
                anchors.fill: parent
                profile: front.webProfile
                backgroundColor: "white"
                onNewWindowRequested: request => popup.createObject(page).adopt(request)
            }
        }
    }

    // Some sites sign in through a second window.
    Component {
        id: popup
        QQC2.ApplicationWindow {
            id: small
            width: 560
            height: 700
            title: inner.url.toString()
            function adopt(request) { request.openIn(inner); show() }
            onClosing: destroy()
            PixelStage {
                anchors.fill: parent
                WebEngineView {
                    id: inner
                    anchors.fill: parent
                    profile: front.webProfile
                    onWindowCloseRequested: small.close()
                }
            }
        }
    }
}
