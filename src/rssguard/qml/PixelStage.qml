import QtQuick

// Holds a web page. Web pages are pictures: they must start and end on physical pixels to stay sharp.
Item {
    id: stage
    default property alias content: page.data
    readonly property real ratio: front.pixelRatio
    Item {
        id: page
        y: Math.ceil(stage.y * stage.ratio) / stage.ratio - stage.y
        width: Math.floor(stage.width * stage.ratio) / stage.ratio
        height: Math.floor((stage.height - y) * stage.ratio) / stage.ratio
    }
}
