import QtQuick 2.15
import QtQuick.Controls 2.15

// Figures of the flight as television shows them: speed and height after 20 m, after 100 m on large
// hills and at the landing. Each box replaces the one before; replays show none.
Item {
    id: box
    objectName: "jump3DFlightData"
    property var scene
    readonly property var figures: scene ? scene.flightData || ({}) : ({})
    readonly property bool live: !!scene && scene.flightGraphics && scene.playing && scene.hasJump && !scene.replaying
    readonly property bool landed: live && scene.phase>=3
    property bool landingOver: false // the landing box leaves after a while
    readonly property string stage: !live ? "" : landed ? (landingOver ? "" : "landing")
        : figures.after100 && scene.distance>=100 ? "after100" : figures.after20 && scene.distance>=20 ? "after20" : ""
    property string kept: ""  // what is drawn while the box fades away
    property var keptFigures: ({})
    // Read from the figures themselves: a binding may not have followed the new stage yet.
    onStageChanged: if(stage.length){kept=stage;keptFigures=figures[stage] || ({})}
    onLandedChanged: {landingOver=false;if(landed)leave.restart();else leave.stop()}
    Timer { id: leave; interval: 4800; onTriggered: box.landingOver=true }
    implicitWidth: Theme.dp(176); implicitHeight: column.implicitHeight
    width: implicitWidth; height: implicitHeight
    opacity: stage.length ? 1 : 0; visible: opacity>0
    Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
    Accessible.role: Accessible.StaticText
    Accessible.name: title.text+": "+number(keptFigures.speed)+" "+qsTr("km/h")+", "+number(keptFigures.height)+" "+qsTr("m")
    function number(value) {return Number(value || 0).toLocaleString(Qt.locale(Theme.localeName),'f',1)}

    // Small pictograms drawn in the colour of the text.
    component Pictogram: Canvas {
        property string kind // "speed", "height" or "slope"
        property color tint: "#16202c"
        width: Theme.dp(22); height: Theme.dp(22)
        onKindChanged: requestPaint()
        onPaint: {
            var c=getContext("2d");c.reset();var w=width,h=height,l=Math.max(1.5,w/11)
            c.strokeStyle=tint;c.fillStyle=tint;c.lineWidth=l;c.lineCap="round";c.lineJoin="round"
            if(kind==="speed") {
                c.beginPath();c.arc(w/2,h*.62,w*.40,Math.PI*1.05,Math.PI*1.95,false);c.stroke()
                c.beginPath();c.moveTo(w/2,h*.62);c.lineTo(w*.72,h*.34);c.stroke()
                c.beginPath();c.arc(w/2,h*.62,l*1.1,0,Math.PI*2);c.fill()
            } else if(kind==="height") {
                c.beginPath();c.moveTo(w*.18,h*.88);c.lineTo(w*.82,h*.88);c.stroke()
                c.beginPath();c.moveTo(w/2,h*.74);c.lineTo(w/2,h*.14);c.stroke()
                c.beginPath();c.moveTo(w*.32,h*.32);c.lineTo(w/2,h*.12);c.lineTo(w*.68,h*.32);c.stroke()
            } else {
                c.beginPath();c.moveTo(w*.10,h*.30);c.lineTo(w*.90,h*.86);c.lineTo(w*.10,h*.86);c.closePath();c.stroke()
                c.beginPath();c.moveTo(w*.62,h*.18);c.lineTo(w*.62,h*.52);c.stroke()
            }
        }
    }
    component Figure: Rectangle {
        property string kind
        property alias value: valueText.text
        property string unit
        width: box.width; height: Theme.bodyMetrics.height+Theme.dp(14)
        color: "#f4f6f8"
        Pictogram { id: icon; kind: parent.kind; x: Theme.dp(10); anchors.verticalCenter: parent.verticalCenter }
        Row {
            anchors { left: icon.right; leftMargin: Theme.dp(10); verticalCenter: parent.verticalCenter }
            spacing: Theme.dp(5)
            Label { id: valueText; color: "#16202c"; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Font.ExtraBold; Accessible.ignored: true }
            Label { anchors.baseline: valueText.baseline; text: parent.parent.unit; color: "#16202c"; font.pointSize: Theme.caption; font.weight: Font.DemiBold; font.capitalization: Font.AllUppercase; Accessible.ignored: true }
        }
    }
    Column {
        id: column
        width: box.width; spacing: Theme.dp(2)
        Figure { id: speedFigure; kind: "speed"; unit: qsTr("km/h"); value: box.number(box.keptFigures.speed) }
        Figure { id: heightFigure; kind: box.kept==="landing" ? "slope" : "height"; unit: qsTr("m"); value: box.number(box.keptFigures.height) }
        Rectangle {
            width: box.width; height: title.implicitHeight+Theme.dp(10)
            color: Theme.stadium
            Rectangle { width: Theme.dp(4); height: parent.height; color: Theme.signal }
            Label {
                id: title
                x: Theme.dp(12); anchors.verticalCenter: parent.verticalCenter
                text: box.kept==="landing" ? qsTr("Lądowanie") : box.kept==="after100" ? qsTr("Po 100 m") : qsTr("Po 20 m")
                color: Theme.snow; font.pointSize: Theme.caption; font.weight: Font.Bold; font.capitalization: Font.AllUppercase; font.letterSpacing: Theme.dp(1)
            }
        }
    }
}
