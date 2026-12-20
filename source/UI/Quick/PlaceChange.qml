import QtQuick 2.15
import QtQuick.Controls 2.15

// How many places somebody has gone up or down: a chevron and the number, nothing when the place is the same.
Item {
    id: mark
    property int change: 0
    property color up: Theme.success
    property color down: Theme.danger
    readonly property color tint: change>0 ? up : down
    implicitWidth: Theme.dp(34); implicitHeight: Theme.captionMetrics.height
    visible: change!==0
    Accessible.ignored: true // the row says it in words
    Item {
        anchors.verticalCenter: parent.verticalCenter
        width: Theme.dp(10); height: Theme.dp(6)
        rotation: mark.change>0 ? 0 : 180
        Rectangle { width: Theme.dp(6.5); height: Theme.dp(1.8); radius: height/2; color: mark.tint; x: Theme.dp(-.2); anchors.verticalCenter: parent.verticalCenter; rotation: -42; antialiasing: true }
        Rectangle { width: Theme.dp(6.5); height: Theme.dp(1.8); radius: height/2; color: mark.tint; x: Theme.dp(3.8); anchors.verticalCenter: parent.verticalCenter; rotation: 42; antialiasing: true }
    }
    Label { x: Theme.dp(13); anchors.verticalCenter: parent.verticalCenter; text: Math.abs(mark.change); color: mark.tint; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
}
