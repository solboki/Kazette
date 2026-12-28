import org.kde.kirigami as Kirigami

// Line icon shipped with Kazette: same look with any icon theme.
Kirigami.Icon {
    property string name
    source: name.length > 0 ? "qrc:/kazette/icons/" + name + ".svg" : ""
    isMask: true
    color: Kirigami.Theme.textColor
}
