import QtQuick 2.15
import QtQuick.Controls 2.15

// One line of a television table: place, flag, change of places, name, a quiet note and the value.
// The biggest rise of the table glows green around the flag.
Item {
    id: line
    property var entry: ({})
    property bool arrows: false
    property bool compact: false
    property real noteWidth: 0
    property real valueWidth: Theme.dp(74)
    readonly property bool leader: !!entry.leader
    readonly property bool best: !!entry.best && Number(entry.change || 0)>0
    readonly property int change: Number(entry.change || 0)
    readonly property bool pictured: !!entry.photo && !compact
    opacity: entry.dim ? .55 : 1
    Accessible.role: Accessible.Row
    Accessible.name: (entry.lead ? entry.lead+". " : "")+(entry.name || "")+(entry.value ? ", "+entry.value : "")+(arrows && change!==0 ? ", "+(change>0 ? qsTr("w górę o %1").arg(change) : qsTr("w dół o %1").arg(-change)) : "")
    Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } color: line.leader ? Qt.rgba(Theme.signal.r,Theme.signal.g,Theme.signal.b,.17) : Qt.rgba(1,1,1,.055) }
    Rectangle { visible: line.leader; width: Theme.dp(3); height: parent.height-2; y: 1; radius: width/2; color: Theme.signal }
    Rectangle { // the glow of the biggest rise
        visible: line.best
        x: Theme.dp(26); width: Theme.dp(118); height: parent.height-2; y: 1
        gradient: Gradient { orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#0030c05a" }
            GradientStop { position: .3; color: "#d82f9e4c" }
            GradientStop { position: .72; color: "#d82f9e4c" }
            GradientStop { position: 1; color: "#002f9e4c" } }
    }
    Label { id: lead; width: Theme.dp(38); height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: line.entry.lead ? line.entry.lead : "–"; color: line.leader ? Theme.signal : Theme.snow; font.family: Theme.displayFamily; font.pointSize: line.compact ? Theme.body : Theme.section; font.weight: Theme.displayWeight }
    Image { id: flag; x: Theme.dp(50); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(line.compact ? 22 : 28); height: width*2/3; source: line.entry.flag || ""; sourceSize.width: 84; sourceSize.height: 56; fillMode: Image.PreserveAspectFit; asynchronous: true }
    Item {
        id: moves
        visible: line.arrows
        x: Theme.dp(86); width: visible ? Theme.dp(34) : 0; height: parent.height
        PlaceChange { anchors.verticalCenter: parent.verticalCenter; change: line.change; up: line.best ? "#ffffff" : "#5fd67f"; down: "#f08a7b" }
        Label { visible: line.change===0 && line.entry.change!==undefined; x: Theme.dp(2); anchors.verticalCenter: parent.verticalCenter; text: "="; color: Theme.headerMuted; font.pointSize: Theme.caption }
        Label { visible: !!line.entry.fresh; anchors.verticalCenter: parent.verticalCenter; text: qsTr("nowe"); color: Theme.headerMuted; font.pointSize: Theme.caption-1.5 }
    }
    Rectangle { // a photo, when the package has one
        id: photo
        visible: line.pictured
        x: moves.x+moves.width+Theme.dp(line.arrows ? 4 : 0); anchors.verticalCenter: parent.verticalCenter
        width: visible ? line.height-Theme.dp(4) : 0; height: width; radius: Theme.dp(3); color: Qt.rgba(1,1,1,.12); clip: true
        Image { anchors.fill: parent; source: line.pictured ? line.entry.photo : ""; sourceSize.width: 96; fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop; asynchronous: true }
    }
    LeaderBib { id: bib; x: note.x-width-Theme.dp(8); shade: line.entry.bib || "" }
    BroadcastName {
        x: photo.visible ? photo.x+photo.width+Theme.dp(8) : photo.x
        width: Math.max(0,bib.x-x-(bib.visible ? Theme.dp(6) : 0)); height: parent.height; verticalAlignment: Text.AlignVCenter
        full: line.entry.name || ""; country: line.entry.country || ""; whole: !!line.entry.whole
        font.pointSize: line.compact ? Theme.caption : Theme.body
    }
    Label { id: note; x: value.x-width-Theme.dp(8); width: line.noteWidth; height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: line.entry.note || (line.entry.place ? qsTr("%1. miejsce").arg(line.entry.place) : ""); color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption; elide: Text.ElideRight }
    Label { id: value; x: parent.width-width-Theme.dp(10); width: line.valueWidth; height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: line.entry.value || ""; color: line.leader ? Theme.signal : Theme.snow; font.family: Theme.mono; font.pointSize: line.compact ? Theme.caption : Theme.body; font.weight: Font.DemiBold }
}
