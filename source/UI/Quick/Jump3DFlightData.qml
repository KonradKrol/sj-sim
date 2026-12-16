import QtQuick 2.15
import QtQuick.Controls 2.15

// Figures of the flight as television shows them: speed and height after 20 m, after 100 m on large
// hills and at the landing. Small boxes side by side: each joins the ones before, none replaces another,
// and every box of the jump has its place from the start, so nothing moves. Replays show none.
Item {
    id: box
    objectName: "jump3DFlightData"
    property var scene
    readonly property var figures: scene ? scene.flightData || ({}) : ({})
    readonly property bool live: !!scene && scene.flightGraphics && scene.playing && scene.hasJump && !scene.replaying
    readonly property bool landed: live && scene.phase>=3
    // Passed once, the figures stay until the boxes leave together.
    property bool seen20: false
    property bool seen100: false
    property bool seenLanding: false
    property bool over: false // a while after the landing all boxes leave
    readonly property bool shown: live && !over && (seen20 || seenLanding)
    readonly property string stage: !shown ? "" : seenLanding ? "landing" : seen100 ? "after100" : "after20" // the latest one
    // A new jump starts clean; a pause only hides the boxes, the figures come straight back.
    onLiveChanged: if(live){seen20=false;seen100=false;seenLanding=false;over=false;mark()}
    function mark() {
        if(!live)return
        const metres=scene.distance
        if(figures.after20 && (landed || metres>=20))seen20=true
        if(figures.after100 && (landed || metres>=100))seen100=true
        if(landed)seenLanding=true
    }
    Connections {
        target: box.scene
        function onTelemetryChanged() {box.mark()}
    }
    onLandedChanged: {if(landed){over=false;leave.restart()}else leave.stop()}
    Timer { id: leave; interval: 5200; onTriggered: box.over=true }
    implicitWidth: row.implicitWidth; implicitHeight: row.implicitHeight
    width: implicitWidth; height: implicitHeight
    opacity: shown ? 1 : 0; visible: opacity>0
    Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
    Accessible.role: Accessible.StaticText
    Accessible.name: [first,second,third].filter(function(card){return card.visible && card.on}).map(function(card){return card.spoken}).join(". ")
    function number(value) {return Number(value || 0).toLocaleString(Qt.locale(Theme.localeName),'f',1)}

    // Small pictograms drawn in the colour of the text.
    component Pictogram: Canvas {
        property string kind // "speed", "height" or "slope"
        property color tint: Theme.headerMuted
        width: Theme.dp(12); height: Theme.dp(12)
        onKindChanged: requestPaint()
        onTintChanged: requestPaint()
        onPaint: {
            var c=getContext("2d");c.reset();var w=width,h=height,l=Math.max(1.2,w/9)
            c.strokeStyle=tint;c.fillStyle=tint;c.lineWidth=l;c.lineCap="round";c.lineJoin="round"
            if(kind==="speed") {
                c.beginPath();c.arc(w/2,h*.66,w*.42,Math.PI*1.05,Math.PI*1.95,false);c.stroke()
                c.beginPath();c.moveTo(w/2,h*.66);c.lineTo(w*.74,h*.36);c.stroke()
            } else if(kind==="height") {
                c.beginPath();c.moveTo(w*.15,h*.9);c.lineTo(w*.85,h*.9);c.stroke()
                c.beginPath();c.moveTo(w/2,h*.74);c.lineTo(w/2,h*.14);c.stroke()
                c.beginPath();c.moveTo(w*.28,h*.36);c.lineTo(w/2,h*.12);c.lineTo(w*.72,h*.36);c.stroke()
            } else {
                c.beginPath();c.moveTo(w*.08,h*.28);c.lineTo(w*.92,h*.88);c.lineTo(w*.08,h*.88);c.closePath();c.stroke()
            }
        }
    }
    component Card: Item {
        id: card
        property string caption
        property var values: ({})
        property bool on: false
        property bool slope: false // at the landing the height is measured over the slope just before it
        readonly property string speedText: box.number(values.speed)+" "+qsTr("km/h")
        readonly property string heightText: box.number(values.height)+" "+qsTr("m")
        readonly property string spoken: caption+": "+speedText+", "+heightText
        implicitWidth: Math.max(Theme.dp(96),lines.implicitWidth+Theme.dp(20)); implicitHeight: lines.implicitHeight+Theme.dp(12)
        opacity: on ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
        Jump3DGlass { anchors.fill: parent }
        Column {
            id: lines
            x: Theme.dp(10); anchors.verticalCenter: parent.verticalCenter; spacing: Theme.dp(1)
            Label { text: card.caption; color: Theme.headerMuted; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold; font.capitalization: Font.AllUppercase; font.letterSpacing: Theme.dp(0.5); Accessible.ignored: true }
            Row {
                spacing: Theme.dp(5)
                Pictogram { kind: "speed"; anchors.verticalCenter: parent.verticalCenter }
                Label { text: card.speedText; color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.ignored: true }
            }
            Row {
                spacing: Theme.dp(5)
                Pictogram { kind: card.slope ? "slope" : "height"; anchors.verticalCenter: parent.verticalCenter }
                Label { text: card.heightText; color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.ignored: true }
            }
        }
    }
    Row {
        id: row
        anchors.right: parent.right
        spacing: Theme.dp(6)
        Card { id: first; visible: !!box.figures.after20; caption: qsTr("Po 20 m"); values: box.figures.after20 || ({}); on: box.seen20 }
        Card { id: second; visible: !!box.figures.after100; caption: qsTr("Po 100 m"); values: box.figures.after100 || ({}); on: box.seen100 }
        Card { id: third; visible: !!box.figures.landing; caption: qsTr("Lądowanie"); values: box.figures.landing || ({}); on: box.seenLanding; slope: true }
    }
}
