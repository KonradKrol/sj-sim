import QtQuick 2.15
import QtQuick.Controls 2.15

// The athletes still to jump in this round, from the one on the beam on, in the place of the standings.
Item {
    id: board
    objectName: "jump3DStartList"
    property var list: ({})
    property real room: 400       // height that may be used
    property int longest: 15      // athletes shown at most
    readonly property var rows: list.rows || []
    readonly property int remaining: Number(list.remaining || 0)
    readonly property real rowHeight: Theme.captionMetrics.height+Theme.dp(8)
    function fitting(space) {return Math.max(3,Math.min(longest,Math.floor(space/rowHeight)))}
    readonly property real free: room-header.height-Theme.dp(22)
    readonly property int capacity: remaining<=fitting(free) ? fitting(free) : fitting(free-foot.height-Theme.dp(6)) // the last line takes its place only when there is more
    readonly property bool ranked: rows.some(function(row){return !!row.place}) // after the first round the place counts
    readonly property int below: Math.max(0,remaining-reader.first-capacity) // still under the visible ones
    implicitHeight: content.implicitHeight+Theme.dp(18)
    Accessible.role: Accessible.Table
    Accessible.name: qsTr("Lista startowa")
    onRowsChanged: reader.show(rows)
    Component.onCompleted: reader.show(rows)
    Rectangle {
        anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2)
        color: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.66)
        border.width: 1; border.color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,.12)
    }
    Column {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.dp(9) }
        spacing: Theme.dp(4)
        Item {
            id: header
            width: parent.width; height: Theme.bodyMetrics.height+Theme.dp(4)
            Label { x: Theme.dp(4); anchors.verticalCenter: parent.verticalCenter; text: qsTr("Lista startowa"); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section*.95; font.weight: Theme.displayWeight }
            Label { visible: board.ranked || text.length>0; anchors { right: parent.right; rightMargin: Theme.dp(6); verticalCenter: parent.verticalCenter } text: reader.range.length ? reader.range : board.ranked ? qsTr("miejsce") : ""; color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
        }
        ListView {
            id: lines
            width: parent.width; height: Math.min(count,board.capacity)*board.rowHeight
            interactive: reader.longer; clip: reader.longer; boundsBehavior: Flickable.StopAtBounds
            delegate: Item {
                id: line
                required property var modelData
                required property int index
                readonly property bool beam: index===0 // the athlete on the beam
                width: lines.width; height: board.rowHeight
                Accessible.role: Accessible.Row
                Accessible.name: qsTr("Numer %1").arg(modelData.number)+", "+modelData.name+(modelData.place ? ", "+qsTr("%1. miejsce").arg(modelData.place) : "")
                Rectangle { anchors.fill: parent; radius: Theme.dp(4); color: Theme.signal; visible: line.beam }
                Label { x: Theme.dp(4); width: Theme.dp(26); anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: line.modelData.number || ""; color: line.beam ? Theme.stadium : Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.ignored: true }
                Image { x: Theme.dp(38); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(20); height: Theme.dp(14); source: line.modelData.flag || ""; sourceSize.width: 40; sourceSize.height: 28; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
                LeaderBib { id: bib; x: placeText.x-width-Theme.dp(6); shade: line.modelData.bib || "" }
                Label { anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(65); width: Math.max(0,bib.x-x-(bib.visible ? Theme.dp(5) : 0)); text: line.modelData.name; elide: Text.ElideRight; color: line.beam ? Theme.stadium : Theme.snow; font.pointSize: Theme.caption; font.weight: line.beam ? Font.DemiBold : Font.Normal; Accessible.ignored: true }
                Label { id: placeText; anchors.verticalCenter: parent.verticalCenter; x: parent.width-width-Theme.dp(6); text: line.modelData.place ? line.modelData.place+"." : ""; color: line.beam ? Theme.stadium : Theme.snow; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.ignored: true }
            }
        }
        Label { visible: board.rows.length===0; width: parent.width; leftPadding: Theme.dp(4); wrapMode: Text.WordWrap; text: qsTr("W tej serii wszyscy już skoczyli."); color: Theme.headerMuted; font.pointSize: Theme.caption }
        Label { id: foot; visible: board.remaining>board.capacity; leftPadding: Theme.dp(4); text: board.below>0 ? qsTr("Dalej jeszcze %1").arg(board.below) : qsTr("Koniec listy"); color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
    }
    function turn(way) {reader.scroll(way*Math.max(1,capacity-1))} // almost a whole page
    HoverHandler { id: pointer }
    Jump3DReader { id: reader; hovered: pointer.hovered; objectName: "jump3DStartListReader"; anchors.fill: parent; list: lines; row: board.rowHeight }
}
