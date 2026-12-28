import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog
    title: qsTr("About Kazette")
    preferredWidth: 460
    padding: 24
    standardButtons: Kirigami.Dialog.Close
    readonly property var about: front.about

    component Line: QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.StyledText
        linkColor: Kirigami.Theme.linkColor
        onLinkActivated: link => Qt.openUrlExternally(link)
        HoverHandler { cursorShape: parent.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
    }

    ColumnLayout {
        spacing: 10
        Image { Layout.alignment: Qt.AlignHCenter; source: "qrc:/graphics/kazette.svg"; sourceSize: Qt.size(72, 72) }
        QQC2.Label { Layout.alignment: Qt.AlignHCenter; text: "Kazette"; font.pixelSize: 22; font.weight: Font.Bold }
        Line { text: "© 2026 " + dialog.about.author + "<br><a href=\"mailto:" + dialog.about.email + "\">" + dialog.about.email + "</a>" }
        Line { text: "<a href=\"" + dialog.about.url + "\">" + dialog.about.url.replace("https://", "") + "</a>" }
        Kirigami.Separator { Layout.fillWidth: true; Layout.topMargin: 6; Layout.bottomMargin: 6 }
        Line { text: qsTr("Developed with the help of a large language model:") + "<br><b>" + dialog.about.model + "</b><br>" + qsTr("used through %1, by Anthropic").arg(dialog.about.tool) }
        Kirigami.Separator { Layout.fillWidth: true; Layout.topMargin: 6; Layout.bottomMargin: 6 }
        Line { text: qsTr("Built on the engine of %1, © 2011-2026 %2").arg("<a href=\"" + dialog.about.engineUrl + "\">" + dialog.about.engine + "</a>").arg(dialog.about.engineAuthor) }
        Line { opacity: 0.65; font.pixelSize: 12; text: qsTr("Free software, GPL 3 license.") + " Qt " + dialog.about.qt + (dialog.about.revision ? " · " + dialog.about.revision : "") }
    }
}
