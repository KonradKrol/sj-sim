import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// The standings of the season with the points that everybody already has for sure in this competition.
ColumnLayout {
    id: board
    objectName: "raceSeasonStandings"
    property var season: ({})
    readonly property var rows: season.rows || []
    readonly property var names: season.names || []
    spacing: Theme.dp(6)
    function follow() {
        for(let i=0;i<rows.length;++i) {
            const now=rows[i],entry={place:now.place,change:now.change,name:now.name,flag:now.flag || "",points:now.points,gained:now.gained || "",waiting:!!now.waiting,latest:!!now.latest}
            let at=-1
            for(let k=i;k<places.count;++k)if(places.get(k).name===now.name){at=k;break}
            if(at<0)places.insert(i,entry)
            else {if(at!==i)places.move(at,i,1);places.set(i,entry)}
        }
        if(places.count>rows.length)places.remove(rows.length,places.count-rows.length)
    }
    onRowsChanged: follow()
    Component.onCompleted: follow()
    ListModel { id: places }
    SChoice {
        objectName: "raceSeasonChoice"
        visible: board.names.length>1
        Layout.fillWidth: true
        model: board.names; currentIndex: Math.max(0,board.season.selected || 0)
        Accessible.name: qsTr("Klasyfikacja sezonu")
        onActivated: function(index){ui.chooseVirtualStandings(board.season.ids[index])}
    }
    ListView {
        id: list
        objectName: "raceSeasonList"
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true; model: places; boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: list.contentHeight>list.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        delegate: Rectangle {
            id: entry
            required property int place
            required property int change
            required property string name
            required property string flag
            required property string points
            required property string gained
            required property bool waiting
            required property bool latest
            width: list.width; height: Math.max(Theme.dp(26),Theme.bodyMetrics.height+Theme.dp(8))
            color: latest ? Theme.selection : Theme.surface
            Accessible.role: Accessible.ListItem
            Accessible.name: place+". "+name+", "+points+" "+qsTr("pkt")+(change>0 ? ", "+qsTr("awans o %1").arg(change) : change<0 ? ", "+qsTr("spadek o %1").arg(-change) : "")+(waiting ? ", "+qsTr("jeszcze nie skakał") : "")
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.divider }
            RowLayout {
                anchors { fill: parent; leftMargin: Theme.dp(6); rightMargin: Theme.dp(10) }
                spacing: Theme.dp(6); opacity: entry.waiting ? .5 : 1
                Label { text: entry.place+"."; color: Theme.ink; font.pointSize: Theme.body; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignRight; Layout.preferredWidth: Theme.dp(28) }
                Item { Layout.preferredWidth: Theme.dp(34); Layout.fillHeight: true; PlaceChange { anchors.verticalCenter: parent.verticalCenter; change: entry.change } }
                Image { source: entry.flag; visible: source.toString().length>0; Layout.preferredWidth: Theme.dp(20); Layout.preferredHeight: Theme.dp(14); sourceSize: Qt.size(40,28); fillMode: Image.PreserveAspectFit }
                Label { text: entry.name; color: Theme.ink; font.pointSize: Theme.body; elide: Text.ElideRight; Layout.fillWidth: true; Layout.minimumWidth: 0 }
                Label { visible: entry.gained.length>0 && list.width>Theme.dp(250); text: "+"+entry.gained; color: Theme.muted; font.family: Theme.mono; font.pointSize: Theme.caption }
                Label { text: entry.points; color: Theme.ink; font.family: Theme.mono; font.pointSize: Theme.body; horizontalAlignment: Text.AlignRight; Layout.minimumWidth: Theme.dp(44) }
            }
        }
        move: Transition { NumberAnimation { properties: "y"; duration: Theme.motion*3; easing.type: Easing.OutCubic } }
        displaced: Transition { NumberAnimation { properties: "y"; duration: Theme.motion*3; easing.type: Easing.OutCubic } }
        Label { anchors.centerIn: parent; width: parent.width-Theme.dp(24); visible: places.count===0; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; text: (ui.context.seasonStandings || {}).note || qsTr("Punkty pojawią się po pierwszym skoku."); color: Theme.muted; font.pointSize: Theme.body }
    }
}
