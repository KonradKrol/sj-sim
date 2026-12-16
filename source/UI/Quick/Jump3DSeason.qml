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
    readonly property real fixedHeight: header.height+Theme.dp(24)+(chooser.visible ? chooser.height+Theme.dp(4) : 0)
    readonly property int capacity: Math.max(3,Math.min(longest,Math.floor((room-fixedHeight)/rowHeight)-1))
    readonly property var latest: rows.find(function(row){return row.latest}) || null
    readonly property var shown: rows.slice(0,capacity).concat(latest && rows.indexOf(latest)>=capacity ? [latest] : [])
    implicitHeight: content.implicitHeight+Theme.dp(18)
    Accessible.role: Accessible.Table
    Accessible.name: qsTr("Wirtualna klasyfikacja")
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
        Repeater {
            model: board.shown
            Item {
                id: line
                required property var modelData
                required property int index
                readonly property bool strong: !!modelData.latest
                readonly property color ink: strong ? Theme.stadium : Theme.snow
                width: content.width; height: board.rowHeight
                Accessible.role: Accessible.Row
                Accessible.name: modelData.place+". "+modelData.name+", "+modelData.points
                Rectangle { anchors.fill: parent; radius: Theme.dp(4); color: Theme.signal; visible: line.strong }
                Item {
                    anchors.fill: parent; opacity: line.modelData.waiting ? .5 : 1
                    Label { x: Theme.dp(4); width: Theme.dp(26); anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: line.modelData.place; color: line.strong ? Theme.stadium : Theme.headerMuted; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                    PlaceChange { x: Theme.dp(36); anchors.verticalCenter: parent.verticalCenter; change: line.modelData.change; up: line.strong ? "#145c2c" : "#7fe39a"; down: line.strong ? "#8c1d12" : "#ff9c8c" }
                    Image { x: Theme.dp(68); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(20); height: Theme.dp(14); source: line.modelData.flag || ""; sourceSize.width: 40; sourceSize.height: 28; fillMode: Image.PreserveAspectFit }
                    Label { anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(94); width: pointsText.x-x-Theme.dp(6); text: line.modelData.name; elide: Text.ElideRight; color: line.ink; font.pointSize: Theme.caption; font.weight: line.strong ? Font.DemiBold : Font.Normal }
                    Label { id: pointsText; anchors.verticalCenter: parent.verticalCenter; x: parent.width-width-Theme.dp(6); text: line.modelData.points; color: line.ink; font.family: Theme.mono; font.pointSize: Theme.caption }
                }
            }
        }
        Label { visible: board.rows.length===0; width: parent.width; leftPadding: Theme.dp(4); wrapMode: Text.WordWrap; text: qsTr("Punkty pojawią się po pierwszym skoku."); color: Theme.headerMuted; font.pointSize: Theme.caption }
    }
}
