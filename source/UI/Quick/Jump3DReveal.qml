import QtQuick 2.15

// A part of the result card that unfolds when its value becomes known.
Item {
    id: reveal
    property bool shown: false
    default property alias parts: holder.data
    readonly property Item body: holder.children.length ? holder.children[0] : null
    readonly property real fullHeight: body ? body.implicitHeight : 0
    property real progress: shown ? 1 : 0
    Behavior on progress { NumberAnimation { duration: Theme.motion*2; easing.type: Easing.OutCubic } }
    height: fullHeight*progress
    implicitHeight: height
    visible: progress>0
    clip: progress<1
    opacity: progress
    Item { id: holder; width: parent.width; height: reveal.fullHeight }
}
