import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// What waits for the jumper: the wind on every section of the hill, as before the jump in
// the competition screen, and the distances that give the lead and the next round.
Item {
    id: conditions
    property string title
    property var sections: []
    property real forecast: 0
    property string toBeat
    property string toAdvance
    property bool plastic // white rows belong to the summer mats, so the line is amber there
    property real travelled: -1 // metres flown so far, negative outside the flight
    property bool advanceKnown: toAdvance.length>0 && toAdvance!=="-" && toAdvance!=="—"
    implicitHeight: column.implicitHeight+Theme.dp(16)
    component Needed: RowLayout {
        property string caption
        property string value
        property color line
        spacing: Theme.dp(8)
        Accessible.role: Accessible.StaticText; Accessible.name: caption+": "+value
        Rectangle { implicitWidth: Theme.dp(16); implicitHeight: Theme.dp(4); radius: height/2; color: parent.line; border.width: 1; border.color: Qt.rgba(1,1,1,.35) }
        Label { text: parent.caption; color: Theme.headerMuted; font.pointSize: Theme.caption; Layout.fillWidth: true; elide: Text.ElideRight; Accessible.ignored: true }
        Label { text: parent.value; color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.section; font.weight: Font.DemiBold; Accessible.ignored: true }
    }
    Jump3DGlass { anchors.fill: parent }
    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.dp(8) }
        spacing: Theme.dp(4)
        Needed { objectName: "jump3DToBeat"; Layout.fillWidth: true; caption: qsTr("Do prowadzenia"); value: conditions.toBeat.length ? conditions.toBeat : "—"; line: "#1fe05a" }
        Needed { objectName: "jump3DToAdvance"; visible: conditions.advanceKnown; Layout.fillWidth: true; caption: qsTr("Do awansu"); value: conditions.toAdvance; line: conditions.plastic ? "#f0ae2b" : "#20242e" }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: Theme.dp(2)
            Label { text: conditions.title; color: Theme.headerMuted; font.pointSize: Theme.caption; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { objectName: "jump3DForecast"; text: (conditions.forecast>0 ? "+" : "")+Number(conditions.forecast).toLocaleString(Qt.locale(Theme.localeName),'f',2)+" m/s"; color: conditions.forecast>0 ? "#d3f07e" : conditions.forecast<0 ? "#ff9a88" : Theme.snow; font.family: Theme.mono; font.pointSize: Theme.body; font.weight: Font.DemiBold }
        }
        WindSlopePreview {
            objectName: "jump3DSections"
            visible: conditions.sections.length>0
            Layout.fillWidth: true
            compact: true; interactive: false
            samples: conditions.sections
            marker: conditions.travelled
        }
    }
}
