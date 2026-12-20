import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// The duel of a knockout pair as on television, once both athletes have jumped: who goes on is marked.
Item {
    id: duel
    objectName: "jump3DPair"
    property var pair: []
    property bool shown: false
    function points(value) {return Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)}
    property real progress: shown && pair.length===2 ? 1 : 0
    Behavior on progress { NumberAnimation { duration: Theme.motion*3; easing.type: Easing.OutCubic } }
    opacity: progress; visible: progress>0
    implicitWidth: Math.max(Theme.dp(320),rows.implicitWidth+Theme.dp(48)); implicitHeight: rows.implicitHeight+Theme.dp(26)
    Accessible.role: Accessible.StaticText
    Accessible.name: pair.length===2 ? qsTr("Para KO: %1 %2 punktów, %3 %4 punktów").arg(pair[0].name).arg(points(pair[0].points)).arg(pair[1].name).arg(points(pair[1].points)) : ""
    Jump3DGlass { anchors.fill: parent }
    Rectangle { width: Theme.dp(5); height: parent.height-Theme.dp(26); x: Theme.dp(16); anchors.verticalCenter: parent.verticalCenter; color: Theme.signal }
    ColumnLayout {
        id: rows
        anchors { left: parent.left; right: parent.right; leftMargin: Theme.dp(34)-Theme.dp(18)*(1-duel.progress); rightMargin: Theme.dp(14); verticalCenter: parent.verticalCenter }
        spacing: Theme.dp(5)
        Label { text: qsTr("Para KO"); color: Theme.signal; font.pointSize: Theme.caption; font.weight: Font.DemiBold; font.capitalization: Font.AllUppercase; Accessible.ignored: true }
        Repeater {
            model: duel.pair
            RowLayout {
                Layout.fillWidth: true; spacing: Theme.dp(10)
                Accessible.ignored: true
                Image { source: modelData.flag || ""; visible: source.toString().length>0; Layout.preferredWidth: Theme.dp(24); Layout.preferredHeight: Theme.dp(17); sourceSize.width: 48; sourceSize.height: 34; fillMode: Image.PreserveAspectFit }
                Label {
                    text: modelData.name || ""; color: Theme.snow; elide: Text.ElideRight
                    font.family: Theme.displayFamily; font.pointSize: Theme.body+1; font.weight: modelData.winner ? Theme.displayWeight : Font.Normal
                    opacity: modelData.winner || !duel.pair.some(function(p){return p.winner}) ? 1 : .72
                    Layout.fillWidth: true; Layout.minimumWidth: Theme.dp(120)
                }
                Label { text: duel.points(modelData.distance)+" m"; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                Label { text: duel.points(modelData.points); color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.body; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignRight; Layout.minimumWidth: Theme.dp(46) }
                Rectangle {
                    readonly property bool on: !!modelData.winner
                    opacity: on ? 1 : 0; Layout.preferredWidth: tag.implicitWidth+Theme.dp(12); Layout.preferredHeight: tag.implicitHeight+Theme.dp(4)
                    radius: Theme.dp(3); color: Theme.signal
                    Label { id: tag; anchors.centerIn: parent; text: qsTr("Awans"); color: Theme.stadium; font.pointSize: Theme.caption-1; font.weight: Font.Bold }
                }
            }
        }
    }
}
