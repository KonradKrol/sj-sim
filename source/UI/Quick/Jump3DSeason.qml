import QtQuick 2.15
import QtQuick.Controls 2.15

// The standings of the season during the competition, in the place of the standings of the competition.
Item {
    id: board
    objectName: "jump3DSeason"
    property var season: ({})
    property real room: 400
    property int longest: 12
    readonly property var rows: season.rows || []
    readonly property var names: season.names || []
    readonly property real rowHeight: Theme.captionMetrics.height+Theme.dp(8)
    readonly property real fixedHeight: header.height+Theme.dp(24)+(season.note ? Theme.captionMetrics.height*3 : 0)+(chooser.visible ? chooser.height+Theme.dp(4) : 0)
    readonly property int capacity: Math.max(3,Math.min(longest,Math.floor((room-fixedHeight)/rowHeight)-1))
    readonly property int latestAt: rows.findIndex(function(row){return !!row.latest})
    readonly property var latest: latestAt>=0 ? rows[latestAt] : null
    onRowsChanged: reader.show(rows)
    Component.onCompleted: reader.show(rows)
    implicitHeight: content.implicitHeight+Theme.dp(18)
    Accessible.role: Accessible.Table
    Accessible.name: qsTr("Wirtualna klasyfikacja")
    component Line: Item {
        id: line
        property var entry: ({})
        readonly property bool strong: !!entry.latest
        readonly property color ink: strong ? Theme.stadium : Theme.snow
        height: board.rowHeight
        Accessible.role: Accessible.Row
        Accessible.name: entry.place+". "+entry.name+", "+entry.points
        Rectangle { anchors.fill: parent; radius: Theme.dp(4); color: Theme.signal; visible: line.strong }
        Item {
            anchors.fill: parent; opacity: line.entry.waiting ? .5 : 1
            Label { x: Theme.dp(4); width: Theme.dp(26); anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: line.entry.place || ""; color: line.strong ? Theme.stadium : Theme.headerMuted; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
            PlaceChange { x: Theme.dp(36); anchors.verticalCenter: parent.verticalCenter; change: line.entry.change || 0; up: line.strong ? "#145c2c" : "#7fe39a"; down: line.strong ? "#8c1d12" : "#ff9c8c" }
            Image { x: Theme.dp(68); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(20); height: Theme.dp(14); source: line.entry.flag || ""; sourceSize.width: 40; sourceSize.height: 28; fillMode: Image.PreserveAspectFit }
            Label { anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(94); width: pointsText.x-x-Theme.dp(6); text: line.entry.name || ""; elide: Text.ElideRight; color: line.ink; font.pointSize: Theme.caption; font.weight: line.strong ? Font.DemiBold : Font.Normal }
            Label { id: pointsText; anchors.verticalCenter: parent.verticalCenter; x: parent.width-width-Theme.dp(6); text: line.entry.points || ""; color: line.ink; font.family: Theme.mono; font.pointSize: Theme.caption }
        }
    }
    Rectangle {
        anchors.fill: parent; radius: Theme.controlRadius+Theme.dp(2)
        color: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.66)
        border.width: 1; border.color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,.12)
    }
    Column {
        id: content
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.dp(9) }
        spacing: Theme.dp(4)
        Label { id: header; width: parent.width; leftPadding: Theme.dp(4); elide: Text.ElideRight; text: qsTr("Wirtualna klasyfikacja"); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section*.95; font.weight: Theme.displayWeight }
        // The name of the classification; a click shows the next one.
        Item {
            id: chooser
            visible: board.names.length>0
            width: parent.width; height: Theme.captionMetrics.height+Theme.dp(6)
            readonly property bool several: board.names.length>1
            Label { anchors { left: parent.left; right: arrow.left; verticalCenter: parent.verticalCenter } leftPadding: Theme.dp(4); elide: Text.ElideRight; text: board.names[board.season.selected || 0] || ""; color: Theme.headerMuted; font.pointSize: Theme.caption }
            Label { id: arrow; visible: chooser.several; anchors { right: parent.right; rightMargin: Theme.dp(6); verticalCenter: parent.verticalCenter } text: (Number(board.season.selected || 0)+1)+"/"+board.names.length+" ›"; color: nextArea.containsMouse ? Theme.snow : Theme.headerMuted; font.pointSize: Theme.caption }
            MouseArea { id: nextArea; anchors.fill: parent; enabled: chooser.several; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: ui.chooseVirtualStandings(board.season.ids[(Number(board.season.selected || 0)+1)%board.names.length]) }
            Accessible.role: several ? Accessible.Button : Accessible.StaticText
            Accessible.name: several ? qsTr("Następna klasyfikacja sezonu") : board.names[0] || ""
        }
        ListView {
            id: list
            width: parent.width; height: Math.min(count,board.capacity)*board.rowHeight
            interactive: reader.longer; clip: reader.longer; boundsBehavior: Flickable.StopAtBounds
            delegate: Line { required property var modelData; width: list.width; entry: modelData }
        }
        Line { visible: board.latestAt>=board.capacity; opacity: board.latestAt<reader.first+board.capacity && board.latestAt>=reader.first ? 0 : 1; width: parent.width; entry: board.latest || ({}) }
        Label { visible: board.rows.length===0 || !!board.season.note; width: parent.width; leftPadding: Theme.dp(4); wrapMode: Text.WordWrap; text: board.season.note || qsTr("Punkty pojawią się po pierwszym skoku."); color: Theme.headerMuted; font.pointSize: Theme.caption }
    }
    function turn(way) {reader.scroll(way*Math.max(1,capacity-1))} // almost a whole page
    HoverHandler { id: pointer }
    Jump3DReader { id: reader; hovered: pointer.hovered; objectName: "jump3DSeasonReader"; anchors.fill: parent; list: list; row: board.rowHeight }
}
