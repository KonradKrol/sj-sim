import QtQuick 2.15

// Reading the further places of a list that lies on the picture: the wheel or a drag moves it, a thin
// bar tells how much there is. When nobody reads any more, the list goes back to its beginning.
MouseArea {
    id: reader
    property ListView list: null
    property real row: 20             // height of one place
    property bool hovered: false      // the pointer lies on the board
    property bool reading: false      // the viewer has moved the list
    readonly property bool longer: !!list && list.count*row>list.height+1
    readonly property real start: list ? list.originY : 0
    readonly property real most: list ? Math.max(0,list.count*row-list.height) : 0
    readonly property int first: list ? Math.max(0,Math.round((list.contentY-start)/row)) : 0 // the first place to be seen
    readonly property string range: reading && longer ? qsTr("%1–%2 z %3").arg(first+1).arg(Math.min(list.count,first+Math.round(list.height/row))).arg(list.count) : ""
    property string known: ""
    property real target: 0
    // Rows given as a plain list: a new list with the same content must not move anything.
    function show(rows) {
        const now=JSON.stringify(rows)
        if(now===known || !list)return
        const from=list.contentY-start
        known=now;list.model=rows;list.forceLayout();settle(from)
    }
    function scroll(places) {
        if(!longer)return
        if(!glide.running)target=list.contentY-start
        target=Math.max(0,Math.min(most,target+places*row))
        reading=true
        if(Theme.motion===0)list.contentY=start+target
        else {glide.to=start+target;glide.restart()}
    }
    function home() {
        glide.stop();reading=false
        if(!list || Math.abs(list.contentY-start)<1)return
        if(Theme.motion===0)list.contentY=start
        else {glide.to=start;glide.restart()}
    }
    // The content has changed: a list that nobody reads stays at its beginning, a read one where it was.
    function settle(from) {
        if(!list || glide.running && reading)return
        list.contentY=start+(reading ? Math.max(0,Math.min(most,from)) : 0)
    }
    acceptedButtons: Qt.NoButton
    onWheel: function(wheel) {
        wheel.accepted=true // the camera stays where it is
        const delta=wheel.angleDelta.y
        if(delta!==0)scroll(-delta/120*3);else if(wheel.pixelDelta.y!==0)scroll(-wheel.pixelDelta.y/row)
    }
    onVisibleChanged: if(!visible)home()
    onLongerChanged: if(!longer)home()
    Connections { target: reader.list; function onMovementStarted() {glide.stop();reader.reading=true} }
    Timer { interval: 5000; running: reader.reading && !reader.hovered && !(reader.list && reader.list.moving); onTriggered: reader.home() }
    NumberAnimation { id: glide; target: reader.list; property: "contentY"; duration: Theme.motion*1.3; easing.type: Easing.OutCubic }
    Rectangle {
        visible: reader.longer
        readonly property real under: {const moved=reader.list ? reader.list.y+reader.height : 0;return reader.list && moved>=0 ? reader.list.mapToItem(reader,0,0).y : 0}
        x: reader.width-Theme.dp(5); width: Theme.dp(3); radius: width/2; color: Theme.snow
        opacity: reader.reading || reader.hovered ? .6 : .24
        Behavior on opacity { NumberAnimation { duration: Theme.motion } }
        readonly property real share: reader.list ? reader.list.height/Math.max(1,reader.list.count*reader.row) : 1
        height: reader.list ? Math.max(Theme.dp(18),reader.list.height*share) : 0
        y: reader.list ? under+(reader.list.height-height)*Math.max(0,Math.min(1,(reader.list.contentY-reader.start)/Math.max(1,reader.most))) : 0
        Accessible.ignored: true
    }
}
