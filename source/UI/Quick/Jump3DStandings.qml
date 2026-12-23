import QtQuick 2.15
import QtQuick.Controls 2.15

// Current ranking lying on the picture: the first places, the last jump and the line of advancement.
Item {
    id: board
    objectName: "jump3DStandings"
    property var standings: ({})
    property string title
    property real room: 400       // height that may be used
    property int longest: 10      // places shown at most
    property bool medals: false   // the competition is over
    property bool closing: false  // the round is over
    property bool ceremony: false // the podium is shown: the winner stands out instead of the last jump
    readonly property real rowHeight: Theme.captionMetrics.height+Theme.dp(8)
    readonly property var rows: standings.rows || []
    readonly property var duel: standings.duel || []
    readonly property var latest: standings.latest || null
    readonly property bool begun: rows.some(function(row){return row.done}) // somebody has jumped in this round
    readonly property int cut: Number(standings.cut || 0)
    readonly property real fixedHeight: header.height+Theme.dp(22)+(duelPart.visible ? duelPart.height+Theme.dp(8) : 0)+(foot.visible ? foot.height+Theme.dp(6) : 0)
    readonly property int latestAt: rows.findIndex(function(row){return !!row.latest})
    readonly property int capacity: Math.max(3,Math.min(longest,Math.floor((room-fixedHeight)/rowHeight)-1))
    readonly property bool latestBelow: !ceremony && !!latest && (latestAt<0 || latestAt>=capacity)
    property string known: ""
    readonly property bool empty: rows.length===0 && duel.length===0
    implicitHeight: content.implicitHeight+Theme.dp(18)
    Accessible.role: Accessible.Table
    Accessible.name: title
    // The rows keep their athletes, so a change of places is seen as movement.
    function follow() {
        const shown=rows,now=JSON.stringify(shown)
        if(now===known)return
        const from=list.contentY-list.originY
        known=now
        for(let i=0;i<shown.length;++i) {
            const one=shown[i]
            let at=-1
            for(let k=i;k<places.count;++k)if(places.get(k).name===one.name){at=k;break}
            const entry={place:one.place || 0,name:one.name,flag:one.flag || "",points:one.points,metres:one.distance>=0 ? one.distance : -1,latest:!!one.latest,out:!!one.out,done:one.done!==false}
            if(at<0)places.insert(i,entry)
            else {if(at!==i)places.move(at,i,1);places.set(i,entry)}
        }
        if(places.count>shown.length)places.remove(shown.length,places.count-shown.length)
        list.forceLayout();reader.settle(from)
    }
    onRowsChanged: follow()
    Component.onCompleted: follow()
    ListModel { id: places }
    function number(value) {return Number(value).toLocaleString(Qt.locale(Theme.localeName),'f',1)}
    TextMetrics { id: metrics; text: "0000,0"; font.family: Theme.mono; font.pointSize: Theme.caption; font.weight: Font.Bold }
    component Line: Item {
        id: line
        property string place
        property string name
        property string flag
        property real metres: -1
        property string score
        property bool strong: false
        property color medal: "transparent"
        height: board.rowHeight
        Accessible.role: Accessible.Row
        Accessible.name: (place.length ? place+". " : "")+name+(score.length ? ", "+score : "")
        Rectangle { anchors.fill: parent; radius: Theme.dp(4); color: Theme.signal; opacity: line.strong ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } } }
        Rectangle { visible: !line.strong && line.medal.a>0; x: 0; anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(3); height: parent.height*.62; radius: width/2; color: line.medal }
        Label { id: placeText; x: Theme.dp(4); width: Theme.dp(26); anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: line.place; color: line.strong ? Theme.stadium : Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption; font.weight: Font.DemiBold; Accessible.ignored: true }
        Image { id: flagImage; x: Theme.dp(38); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(20); height: Theme.dp(14); source: line.flag; sourceSize.width: 40; sourceSize.height: 28; fillMode: Image.PreserveAspectFit; Accessible.ignored: true }
        Label { anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(65); width: Math.max(0,distanceText.x-x-Theme.dp(6)); text: line.name; elide: Text.ElideRight; color: line.strong ? Theme.stadium : Theme.snow; font.pointSize: Theme.caption; font.weight: line.strong ? Font.Bold : Font.Medium; Accessible.ignored: true }
        Label {
            id: distanceText
            anchors.verticalCenter: parent.verticalCenter
            x: scoreText.x-width-Theme.dp(6)
            text: line.metres>=0 && line.score!=="DSQ" ? board.number(line.metres)+" m" : ""
            color: line.strong ? Theme.stadium : Theme.headerMuted
            opacity: .8
            font.family: Theme.mono
            font.pointSize: Math.max(7,Theme.caption-1)
        }
        Label { id: scoreText; width: metrics.advanceWidth; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter; x: parent.width-width-Theme.dp(6); text: line.score; color: line.strong ? Theme.stadium : Theme.snow; font.family: Theme.mono; font.pointSize: Theme.caption; font.weight: Font.Bold; Accessible.ignored: true }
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
        Item {
            id: header
            width: parent.width; height: Theme.bodyMetrics.height+Theme.dp(4)
            Label { x: Theme.dp(4); anchors.verticalCenter: parent.verticalCenter; text: board.title; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section*.95; font.weight: Theme.displayWeight }
            Label { anchors { right: parent.right; rightMargin: Theme.dp(6); verticalCenter: parent.verticalCenter } text: reader.range; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption-1 }
        }
        // The pair of the moment in a knock-out round.
        Column {
            id: duelPart
            visible: board.duel.length>1 && !board.closing
            width: parent.width
            Label { leftPadding: Theme.dp(4); text: qsTr("Para %1").arg(board.standings.duelNumber || ""); color: Theme.headerMuted; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold }
            Repeater {
                model: board.duel
                Line { required property var modelData; width: duelPart.width; name: modelData.name; flag: modelData.flag || ""; metres: modelData.distance>=0 ? modelData.distance : -1; score: modelData.jumped ? board.number(modelData.points) : "—"; strong: modelData.latest && modelData.jumped }
            }
            Rectangle { width: parent.width; height: 1; color: Theme.snow; opacity: .18 }
        }
        ListView {
            id: list
            width: parent.width; height: Math.min(count,board.capacity)*board.rowHeight
            interactive: reader.longer; clip: reader.longer; boundsBehavior: Flickable.StopAtBounds
            model: places
            delegate: Item {
                id: entry
                required property int index
                required property int place
                required property string name
                required property string flag
                required property real metres
                required property real points
                required property bool latest
                required property bool out
                required property bool done // has already jumped in this round
                readonly property bool last: board.cut>0 && place===board.cut
                readonly property bool marked: board.ceremony ? place===1 && !out : latest
                width: list.width; height: board.rowHeight
                Line {
                    width: parent.width; place: entry.out ? "" : String(entry.place); name: entry.name; flag: entry.flag; metres: entry.metres; score: entry.out ? "DSQ" : board.number(entry.points); strong: entry.marked; opacity: entry.done || !board.begun || board.closing || entry.latest ? 1 : .58
                    medal: !board.medals ? "transparent" : entry.place===1 ? "#f2cc4d" : entry.place===2 ? "#d5dde6" : entry.place===3 ? "#d59a62" : "transparent"
                }
                Rectangle { visible: entry.last; anchors.bottom: parent.bottom; width: parent.width; height: Theme.dp(1.5); color: Theme.signal; opacity: .8 }
            }
            move: Transition { NumberAnimation { properties: "y"; duration: Theme.motion*3; easing.type: Easing.OutCubic } }
            displaced: Transition { NumberAnimation { properties: "y"; duration: Theme.motion*3; easing.type: Easing.OutCubic } }
            add: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motion*3 } }
        }
        Column {
            visible: board.latestBelow
            opacity: board.latestAt>=reader.first && board.latestAt<reader.first+board.capacity ? 0 : 1 // already seen in the list
            width: parent.width
            Line { width: parent.width; place: board.latest ? String(board.latest.place) : ""; name: board.latest ? board.latest.name : ""; flag: board.latest ? board.latest.flag || "" : ""; metres: board.latest && board.latest.distance>=0 ? board.latest.distance : -1; score: !board.latest ? "" : board.latest.out ? "DSQ" : board.number(board.latest.points); strong: true }
        }
        Label { visible: board.empty; width: parent.width; leftPadding: Theme.dp(4); wrapMode: Text.WordWrap; text: qsTr("Pierwsze wyniki pojawią się po pierwszym skoku."); color: Theme.headerMuted; font.pointSize: Theme.caption }
        Label { id: foot; visible: board.cut>0 && !board.medals && !board.empty; leftPadding: Theme.dp(4); text: qsTr("Awans: %1 miejsc").arg(board.cut); color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
    }
    function turn(way) {reader.scroll(way*Math.max(1,capacity-1))} // almost a whole page
    HoverHandler { id: pointer }
    Jump3DReader { id: reader; hovered: pointer.hovered; objectName: "jump3DStandingsReader"; anchors.fill: parent; list: list; row: board.rowHeight }
}
