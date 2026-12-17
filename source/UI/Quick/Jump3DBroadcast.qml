import QtQuick 2.15
import QtQuick.Controls 2.15

// The television programme over the 3D picture: cards before the event, between the rounds and after the
// end. They go on by themselves; everything can be turned by hand, stopped or skipped with one key.
Item {
    id: show
    objectName: "jump3DBroadcast"
    property string part: ""          // "before", "between" or "ending"
    property var cards: []
    property var slides: []
    property int index: -1
    property bool active: false
    property bool held: false         // stopped by the viewer
    property bool sample: false       // the small screen of the settings: no buttons, again from the beginning
    property bool ready: true         // the hill behind the cards can be seen; the time of a card begins then
    property var slide: null          // what is on the screen, follows the index after a short change
    readonly property bool whole: !!appearance && appearance.broadcastWhole
    // Television is read from a distance: the cards grow with the window, the buttons do not.
    readonly property real size: Math.max(1,Math.min(1.75,width/Theme.dp(1320),height/Theme.dp(740)))
    readonly property real wide: width/size
    readonly property bool narrow: wide<Theme.dp(900)
    readonly property bool low: height/size<Theme.dp(600)
    readonly property var card: slide ? slide.card : ({})
    readonly property var rows: slide ? (card.rows || []).slice(slide.from,slide.from+slide.count) : []
    readonly property real room: stage.height-Theme.dp(6)
    readonly property bool listed: ["rows","starters","odds","teams","pairs","battle","settled","hill"].indexOf(card.kind)>=0
    readonly property bool hasLong: cards.some(function(card){return Number(card.perPage || 0)>0 && (card.rows || []).length>Number(card.perPage)})
    signal finished(string part,bool skipped)
    signal shown(var card)            // a new card or the next page of it: the picture may follow
    signal previewChanged()           // another kind of preview was chosen
    signal closeRequested()
    signal customizeRequested()
    property bool controlsShown: true // the buttons leave the picture while nobody needs them
    readonly property bool handy: controlsShown || held || list.touched || kinds.open || hovering.hovered || Theme.motion===0
    visible: opacity>0
    opacity: active ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.motion*2 } }
    Accessible.role: Accessible.Pane
    Accessible.name: part==="before" ? qsTr("Zapowiedź") : part==="between" ? qsTr("Przerwa między seriami") : qsTr("Podsumowanie")

    function cut() {
        const list=[]
        for(let i=0;i<cards.length;++i) {
            const card=cards[i],all=(card.rows || []).length,per=Number(card.perPage || 0)
            if(per>0 && all>per && !whole)
                for(let from=0;from<all;from+=per)list.push({card:card,number:i,from:from,count:Math.min(per,all-from),page:from/per+1,pages:Math.ceil(all/per),seconds:Number(card.pageSeconds || 5)*(card.kind==="rows" && from>=per*3 ? .6 : 1),scrolled:false}) // the first places matter most
            else list.push({card:card,number:i,from:0,count:all,page:1,pages:1,seconds:per>0 && all>per ? Math.max(8,all*.3) : Number(card.seconds || card.pageSeconds || 6),scrolled:all>Math.max(10,per)})
        }
        return list
    }
    function start(name,list) {
        part=name;cards=list || [];held=false;slides=cut()
        if(!slides.length){active=false;slide=null;index=-1;finished(name,false);return false}
        active=true;index=0;slide=slides[0];entrance.restart();clock.restart();shown(slides[0].card)
        return true
    }
    function go(to) {
        if(!active)return
        if(to>=slides.length){if(!sample){end(false);return}to=0;if(slides.length<2){clock.restart();return}}
        to=Math.max(0,to);if(to===index)return
        const turned=slides[to].number===slides[index].number
        index=to;clock.stop()
        if(Theme.motion===0 || turned){slide=slides[to];entrance.restart();clock.restart()}else change.restart()
        shown(slides[to].card)
    }
    function turnTo(to) {if(active && to>=0 && to<slides.length){change.stop();index=to;slide=slides[to];list.touched=false;entrance.restart();clock.restart()}} // at once
    function next() {go(index+1)}
    function back() {go(index-1)}
    function end(skipped) {
        if(!active)return
        active=false;clock.stop();change.stop();finished(part,!!skipped)
    }
    function close() {active=false;clock.stop();change.stop()}
    function key(event) {
        if(!active)return false
        const once=!event.isAutoRepeat
        if(event.key===Qt.Key_Right || event.key===Qt.Key_PageDown)next()
        else if(event.key===Qt.Key_Left || event.key===Qt.Key_PageUp)back()
        else if(event.key===Qt.Key_Space){if(once)held=!held}
        else if(event.key===Qt.Key_Return || event.key===Qt.Key_Enter || event.key===Qt.Key_Escape){if(once)end(true)}
        else if((event.key===Qt.Key_Down || event.key===Qt.Key_Up) && body.item && body.item.scroll)body.item.scroll(event.key===Qt.Key_Down ? 1 : -1)
        else return false
        return true
    }
    onWholeChanged: if(active) {
        const number=slides[index].number;slides=cut()
        let at=0;while(at<slides.length-1 && slides[at].number<number)++at
        index=at;slide=slides[at];clock.restart()
    }
    // The time of the card also draws the line at the bottom.
    NumberAnimation {
        id: clock
        target: show; property: "spent"; from: 0; to: 1
        duration: show.slide ? Math.max(1200,show.slide.seconds*1000) : 5000
        paused: running && (show.held || list.touched || !show.ready)
        onFinished: show.next()
    }
    property real spent: 0
    QtObject { id: list; property bool touched: false } // somebody is reading a long table by hand
    SequentialAnimation {
        id: change
        ParallelAnimation {
            NumberAnimation { target: stage; property: "opacity"; to: 0; duration: Theme.motion*1.1; easing.type: Easing.InQuad }
            NumberAnimation { target: stage; property: "shift"; to: -Theme.dp(34); duration: Theme.motion*1.1; easing.type: Easing.InQuad }
        }
        ScriptAction { script: {show.slide=show.slides[show.index];list.touched=false;entrance.restart();clock.restart()} }
    }
    ParallelAnimation {
        id: entrance
        NumberAnimation { target: stage; property: "opacity"; from: 0; to: 1; duration: Theme.motion*2; easing.type: Easing.OutQuad }
        NumberAnimation { target: stage; property: "shift"; from: Theme.motion===0 ? 0 : Theme.dp(46); to: 0; duration: Theme.motion*3; easing.type: Easing.OutCubic }
    }

    component Glass: Rectangle {
        radius: Theme.dp(8)
        color: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.84)
        border.width: 1; border.color: Qt.rgba(1,1,1,.13)
    }
    component Head: Column {
        property string title: show.card.title || ""
        property string subtitle: show.card.subtitle || ""
        property string side: show.slide && show.slide.pages>1 ? (show.slide.count>1 ? (show.slide.from+1)+"–" : "")+qsTr("%1 z %2").arg(show.slide.from+show.slide.count).arg(show.card.rows.length) : ""
        spacing: Theme.dp(1)
        Item {
            width: parent.width; height: name.implicitHeight
            Rectangle { width: Theme.dp(4); height: name.implicitHeight*.62; anchors.verticalCenter: parent.verticalCenter; color: Theme.signal }
            Label { id: name; x: Theme.dp(14); width: parent.width-x-aside.width-Theme.dp(8); text: parent.parent.title; color: Theme.snow; elide: Text.ElideRight; font.family: Theme.displayFamily; font.pointSize: Theme.title*(show.low ? .8 : 1); font.weight: Theme.displayWeight; font.capitalization: Font.AllUppercase; Accessible.role: Accessible.Heading }
            Label { id: aside; anchors.right: parent.right; anchors.baseline: name.baseline; text: parent.parent.side; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
        }
        Label { x: Theme.dp(14); width: parent.width-x; visible: text.length>0; text: parent.subtitle; color: Theme.headerMuted; elide: Text.ElideRight; font.pointSize: Theme.caption }
    }
    component Words: Label { color: Theme.snow; wrapMode: Text.WordWrap; font.pointSize: Theme.body*1.06; lineHeight: 1.08 }
    component Portrait: Item {
        property real size: Theme.dp(150)
        readonly property bool present: picture.status===Image.Ready
        width: present ? size*.8 : 0; height: size; visible: present; clip: true
        Image { id: picture; anchors.fill: parent; source: show.card.photo || ""; sourceSize.height: 420; fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop }
    }

    Item {
        id: stage
        property real shift: 0
        width: show.wide; height: (show.sample ? show.height : controls.y-Theme.dp(12))/show.size
        scale: show.size; transformOrigin: Item.TopLeft
        transform: Translate { x: stage.shift }
        Loader {
            id: body
            anchors.fill: parent
            sourceComponent: !show.slide ? null : ({title:titleCard,fact:factCard,person:personCard,weather:weatherCard,calendar:calendarCard,field:fieldCard,next:titleCard,view:viewCard})[show.card.kind] || tableCard
        }
    }

    // The opening: where and what.
    Component {
        id: titleCard
        Item {
            Column {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(860)); spacing: 0
                Rectangle {
                    width: Math.min(parent.width,tag.implicitWidth+Theme.dp(30)); height: tag.implicitHeight+Theme.dp(10); color: Theme.signal
                    Label { id: tag; anchors.centerIn: parent; text: show.card.kind==="next" ? show.card.title : show.card.event || ""; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; font.capitalization: Font.AllUppercase }
                }
                Glass {
                    width: parent.width; height: texts.implicitHeight+Theme.dp(28); radius: 0
                    Column {
                        id: texts
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                        spacing: Theme.dp(4)
                        Row {
                            width: parent.width; spacing: Theme.dp(16)
                            Image { id: homeFlag; anchors.verticalCenter: parent.verticalCenter; visible: source.toString().length>0; source: show.card.flag || ""; width: visible ? Theme.dp(54) : 0; height: Theme.dp(36); sourceSize.width: 162; sourceSize.height: 108; fillMode: Image.PreserveAspectFit }
                            Label { width: parent.width-homeFlag.width-parent.spacing; text: show.card.kind==="next" ? show.card.name || "" : show.card.title || ""; color: Theme.snow; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.heading; font.family: Theme.displayFamily; font.pointSize: show.low ? Theme.title*1.3 : Theme.display; font.weight: Theme.displayWeight; elide: Text.ElideRight; Accessible.role: Accessible.Heading }
                        }
                        Words { width: parent.width; visible: text.length>0; text: (show.card.kind==="next" && show.card.event ? show.card.event+"  ·  " : "")+(show.card.note || "") }
                        Label { width: parent.width; visible: text.length>0; text: show.card.tables || ""; color: Theme.signal; elide: Text.ElideRight; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                    }
                }
            }
        }
    }

    // Only the picture; a forerunner is named, so that nobody takes the jump for a part of the event.
    Component {
        id: viewCard
        Item {
            Column {
                anchors { left: parent.left; bottom: parent.bottom }
                visible: !!show.card.title
                width: Math.min(parent.width,Theme.dp(560)); spacing: 0
                Rectangle {
                    width: Math.min(parent.width,who.implicitWidth+Theme.dp(30)); height: who.implicitHeight+Theme.dp(10); color: Theme.signal
                    Label { id: who; anchors.centerIn: parent; text: show.card.title || ""; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
                }
                Glass {
                    visible: why.text.length>0
                    width: Math.min(parent.width,why.implicitWidth+Theme.dp(30)); height: why.height+Theme.dp(16); radius: 0
                    Words { id: why; x: Theme.dp(15); y: Theme.dp(8); width: Math.min(implicitWidth,Theme.dp(530)); text: show.card.text || "" }
                }
            }
        }
    }

    // A sentence with the number it is about.
    Component {
        id: factCard
        Item {
            Glass {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(920)); height: line.implicitHeight+Theme.dp(32)
                Row {
                    id: line
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                    spacing: Theme.dp(22)
                    Portrait { id: face; size: Theme.dp(130); anchors.verticalCenter: parent.verticalCenter }
                    Column {
                        id: number
                        visible: !!show.card.figure
                        width: visible ? Math.max(Theme.dp(130),Math.min(Theme.dp(250),big.implicitWidth,parent.width*.32)) : 0
                        anchors.verticalCenter: parent.verticalCenter
                        Label { id: big; width: parent.width; text: show.card.figure || ""; horizontalAlignment: Text.AlignHCenter; color: Theme.signal; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.section; font.family: Theme.displayFamily; font.pointSize: Theme.display; font.weight: Theme.displayWeight }
                        Label { width: parent.width; text: show.card.unit || ""; visible: text.length>0; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Theme.headerMuted; font.pointSize: Theme.caption }
                    }
                    Column {
                        width: parent.width-number.width-face.width-parent.spacing*((number.visible ? 1 : 0)+(face.visible ? 1 : 0)); spacing: Theme.dp(6)
                        anchors.verticalCenter: parent.verticalCenter
                        Head { width: parent.width }
                        Row {
                            spacing: Theme.dp(10); visible: !!show.card.name; x: Theme.dp(14)
                            Image { anchors.verticalCenter: parent.verticalCenter; source: show.card.flag || ""; visible: source.toString().length>0; width: Theme.dp(28); height: Theme.dp(19); sourceSize.width: 84; sourceSize.height: 56; fillMode: Image.PreserveAspectFit }
                            BroadcastName { full: show.card.name || ""; whole: !!show.card.whole; country: show.card.country || "" }
                        }
                        Words { x: Theme.dp(14); width: parent.width-x; text: show.card.text || "" }
                    }
                }
            }
        }
    }

    // Somebody worth a card of their own.
    Component {
        id: personCard
        Item {
            Glass {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(860)); height: inside.implicitHeight+Theme.dp(34)
                Column {
                    id: inside
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                    spacing: Theme.dp(10)
                    Head { width: parent.width }
                    Row {
                        width: parent.width; spacing: Theme.dp(20)
                        Portrait { id: portrait; size: Theme.dp(show.low ? 130 : 180) }
                        Column {
                            width: parent.width-portrait.width-price.width-parent.spacing*(portrait.visible ? 2 : 1); spacing: Theme.dp(8)
                            Row {
                                spacing: Theme.dp(12)
                                Rectangle { visible: !!show.card.number; width: visible ? Theme.dp(34) : 0; height: Theme.dp(34); radius: Theme.dp(4); color: Theme.snow; anchors.verticalCenter: parent.verticalCenter
                                    Label { anchors.centerIn: parent; text: show.card.number || ""; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight } }
                                Image { anchors.verticalCenter: parent.verticalCenter; source: show.card.flag || ""; visible: source.toString().length>0; width: Theme.dp(42); height: Theme.dp(28); sourceSize.width: 126; sourceSize.height: 84; fillMode: Image.PreserveAspectFit }
                                BroadcastName { anchors.verticalCenter: parent.verticalCenter; full: show.card.name || ""; whole: !!show.card.whole; country: show.card.country || ""; font.family: Theme.displayFamily; font.pointSize: Theme.title*.95 }
                            }
                            Row { // the latest places, the newest on the right
                                visible: (show.card.places || []).length>0; spacing: Theme.dp(6)
                                Repeater {
                                    model: show.card.places || []
                                    Rectangle {
                                        required property var modelData
                                        required property int index
                                        readonly property bool good: modelData>0 && modelData<=3
                                        width: Theme.dp(44); height: Theme.dp(30); radius: Theme.dp(4); color: good ? Theme.signal : Qt.rgba(1,1,1,.09+.035*index)
                                        Label { anchors.centerIn: parent; text: modelData>0 ? modelData+"." : "–"; color: parent.good ? Theme.stadium : Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.body; font.weight: Font.Bold }
                                    }
                                }
                            }
                            Words { width: parent.width; visible: text.length>0; text: show.card.text || "" }
                            Repeater {
                                model: show.card.rows || []
                                Row {
                                    required property var modelData
                                    width: parent.width; spacing: Theme.dp(9)
                                    Rectangle { width: Theme.dp(5); height: width; radius: width/2; color: Theme.signal; y: Theme.bodyMetrics.height/2-height/2 }
                                    Label { width: parent.width-Theme.dp(14); text: modelData; color: Theme.snow; wrapMode: Text.WordWrap; font.pointSize: Theme.body }
                                }
                            }
                        }
                        Column {
                            id: price
                            visible: !!show.card.figure; width: visible ? Theme.dp(show.card.rise ? 190 : (show.card.prices || []).length>0 ? 172 : 130) : 0
                            Label { width: parent.width; text: show.card.figure || ""; horizontalAlignment: Text.AlignRight; color: show.card.rise ? "#5fd67f" : Theme.signal; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.section; font.family: Theme.displayFamily; font.pointSize: Theme.display*(show.low ? .72 : .9); font.weight: Theme.displayWeight }
                            Label { width: parent.width; text: show.card.unit || ""; horizontalAlignment: Text.AlignRight; wrapMode: Text.WordWrap; color: Theme.headerMuted; font.pointSize: Theme.caption }
                            Item { width: 1; height: Theme.dp(8); visible: more.count>0 }
                            Repeater { // the other odds of the same athlete
                                id: more
                                model: show.card.prices || []
                                Item {
                                    required property var modelData
                                    width: price.width; height: cost.implicitHeight+Theme.dp(5)
                                    Rectangle { width: parent.width; height: 1; color: Qt.rgba(1,1,1,.12) }
                                    Label { anchors { left: parent.left; right: cost.left; rightMargin: Theme.dp(6); baseline: cost.baseline } text: modelData.text; color: Theme.headerMuted; elide: Text.ElideRight; font.pointSize: Theme.caption }
                                    Label { id: cost; anchors { right: parent.right; bottom: parent.bottom } text: modelData.value; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Font.Bold }
                                }
                            }
                        }
                    }
                    Column {
                        width: parent.width; spacing: Theme.dp(7); visible: challengers.count>0
                        Rectangle { width: parent.width; height: 1; color: Qt.rgba(1,1,1,.12) }
                        Label { text: qsTr("Najbliżsi rywale i ich kurs na zwycięstwo"); color: Theme.headerMuted; font.pointSize: Theme.caption }
                        Row {
                            width: parent.width; spacing: Theme.dp(18)
                            Repeater {
                                id: challengers
                                model: show.card.rivals || []
                                Item {
                                    required property var modelData
                                    width: (parent.width-2*parent.spacing)/3; height: worth.implicitHeight
                                    Image { id: colours; anchors.verticalCenter: parent.verticalCenter; source: modelData.flag || ""; visible: source.toString().length>0; width: visible ? Theme.dp(24) : 0; height: Theme.dp(16); sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                                    Label { anchors { left: colours.right; leftMargin: Theme.dp(8); right: worth.left; rightMargin: Theme.dp(8); verticalCenter: parent.verticalCenter } text: modelData.name || ""; color: Theme.snow; elide: Text.ElideRight; font.pointSize: Theme.body; font.weight: Font.DemiBold }
                                    Label { id: worth; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: modelData.value || ""; color: Theme.signal; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Font.Bold }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Wind: an arrow seen from above, words first and numbers after them.
    Component {
        id: weatherCard
        Item {
            Glass {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(800)); height: air.implicitHeight+Theme.dp(34)
                Column {
                    id: air
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                    spacing: Theme.dp(10)
                    Head { width: parent.width }
                    Row {
                        width: parent.width; spacing: Theme.dp(24)
                        Item {
                            id: compass
                            visible: !!show.card.known
                            width: visible ? Theme.dp(128) : 0; height: Theme.dp(128)
                            readonly property real speed: Math.sqrt(Math.pow(Number(show.card.head || 0),2)+Math.pow(Number(show.card.cross || 0),2))
                            readonly property bool calm: speed<.15
                            readonly property color tint: calm ? Theme.headerMuted : Number(show.card.head || 0)>0 ? "#c6ec62" : "#ff9a86"
                            Accessible.ignored: true
                            Rectangle { anchors.fill: parent; radius: width/2; color: Qt.rgba(1,1,1,.06); border.width: 1; border.color: Qt.rgba(1,1,1,.2) }
                            Rectangle { anchors.centerIn: parent; width: Theme.dp(26); height: parent.height*.86; color: Qt.rgba(1,1,1,.10) } // the hill from above, the jump goes down
                            Label { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: Theme.dp(5) } text: qsTr("próg"); color: Theme.headerMuted; font.pointSize: Theme.caption-2 }
                            Item {
                                // A wind under the skis blows up the hill, against the jump.
                                anchors.centerIn: parent; width: Theme.dp(30); height: Math.min(1,.45+parent.speed*.18)*parent.height*.72
                                visible: !compass.calm
                                rotation: Math.atan2(Number(show.card.cross || 0),Number(show.card.head || 0))*180/Math.PI
                                Rectangle { width: Theme.dp(5); radius: width/2; height: parent.height-Theme.dp(4); y: Theme.dp(4); anchors.horizontalCenter: parent.horizontalCenter; color: compass.tint }
                                Rectangle { width: Theme.dp(20); height: Theme.dp(5); radius: height/2; color: compass.tint; x: parent.width/2-Theme.dp(17); y: Theme.dp(8); rotation: -45; antialiasing: true }
                                Rectangle { width: Theme.dp(20); height: Theme.dp(5); radius: height/2; color: compass.tint; x: parent.width/2-Theme.dp(3); y: Theme.dp(8); rotation: 45; antialiasing: true }
                                SequentialAnimation on anchors.verticalCenterOffset { running: show.active && Theme.motion>0; loops: Animation.Infinite
                                    NumberAnimation { to: -Theme.dp(5); duration: 900; easing.type: Easing.InOutSine }
                                    NumberAnimation { to: Theme.dp(5); duration: 900; easing.type: Easing.InOutSine } }
                            }
                        }
                        Column {
                            width: parent.width-compass.width-(compass.visible ? parent.spacing : 0); spacing: Theme.dp(8)
                            Label { width: parent.width; text: show.card.words || ""; color: Theme.snow; wrapMode: Text.WordWrap; font.family: Theme.displayFamily; font.pointSize: Theme.title*.92; font.weight: Font.Bold }
                            Words { width: parent.width; text: show.card.text || "" }
                            Grid {
                                columns: 2; columnSpacing: Theme.dp(18); rowSpacing: Theme.dp(3)
                                Repeater {
                                    model: {const cells=[];(show.card.rows || []).forEach(function(row){cells.push({text:row.name,quiet:true});cells.push({text:row.value,quiet:false})});return cells}
                                    Label { required property var modelData; text: modelData.text; color: modelData.quiet ? Theme.headerMuted : Theme.snow; font.pointSize: Theme.body; font.weight: modelData.quiet ? Font.Normal : Font.DemiBold }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Where the season comes from and where it goes.
    Component {
        id: calendarCard
        Item {
            Glass {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: way.implicitHeight+Theme.dp(34)
                Column {
                    id: way
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                    spacing: Theme.dp(12)
                    Head { width: parent.width; subtitle: show.card.text || "" }
                    Rectangle {
                        visible: show.card.progress!==undefined
                        width: parent.width; height: Theme.dp(4); radius: height/2; color: Qt.rgba(1,1,1,.16)
                        Rectangle { width: parent.width*Math.min(1,Number(show.card.progress || 0)); height: parent.height; radius: height/2; color: Theme.signal }
                    }
                    Row {
                        id: stops
                        width: parent.width; spacing: Theme.dp(8)
                        // On a small window the farthest ones stay out.
                        readonly property var chosen: {const rows=show.card.rows || [],most=Math.max(3,Math.floor(width/Theme.dp(132)));if(rows.length<=most)return rows;const now=Math.max(0,rows.findIndex(function(row){return row.when==="now"}));const from=Math.max(0,Math.min(rows.length-most,now-Math.floor(most/2)));return rows.slice(from,from+most)}
                        Repeater {
                            model: stops.chosen
                            Rectangle {
                                required property var modelData
                                readonly property bool now: modelData.when==="now"
                                width: (stops.width-stops.spacing*(stops.chosen.length-1))/Math.max(1,stops.chosen.length); height: Theme.dp(112)
                                radius: Theme.dp(6); color: now ? Theme.signal : Qt.rgba(1,1,1,modelData.when==="past" ? .05 : .10)
                                readonly property color ink: now ? Theme.stadium : Theme.snow
                                readonly property color calm: now ? Theme.stadium : Theme.headerMuted
                                Column {
                                    anchors { fill: parent; margins: Theme.dp(10) } spacing: Theme.dp(3)
                                    Label { width: parent.width; text: parent.parent.now ? qsTr("Dziś") : modelData.date || (modelData.when==="past" ? qsTr("Za nami") : qsTr("Przed nami")); elide: Text.ElideRight; color: parent.parent.calm; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                                    Row {
                                        width: parent.width; spacing: Theme.dp(7)
                                        Image { id: stopFlag; anchors.verticalCenter: parent.verticalCenter; source: modelData.flag || ""; width: Theme.dp(24); height: Theme.dp(16); sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                                        Label { width: parent.width-stopFlag.width-parent.spacing; text: modelData.hill; color: parent.parent.parent.ink; elide: Text.ElideRight; font.family: Theme.displayFamily; font.pointSize: Theme.section*.94; font.weight: Font.Bold }
                                    }
                                    Label { visible: modelData.team; width: parent.width; text: qsTr("Drużynowy"); color: parent.parent.calm; elide: Text.ElideRight; font.pointSize: Theme.caption }
                                    Row {
                                        visible: !!modelData.winner; width: parent.width; spacing: Theme.dp(6)
                                        Image { id: winnerFlag; anchors.verticalCenter: parent.verticalCenter; source: modelData.winnerFlag || ""; width: Theme.dp(18); height: Theme.dp(12); sourceSize.width: 54; sourceSize.height: 36; fillMode: Image.PreserveAspectFit }
                                        Label { width: parent.width-winnerFlag.width-parent.spacing; text: modelData.winner || ""; color: Theme.snow; elide: Text.ElideRight; font.pointSize: Theme.caption; Accessible.name: qsTr("Zwycięstwo: %1").arg(text) }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // A qualification: how many go on and how many go home.
    Component {
        id: fieldCard
        Item {
            Glass {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(800)); height: crowd.implicitHeight+Theme.dp(34)
                Column {
                    id: crowd
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.dp(20) }
                    spacing: Theme.dp(12)
                    Head { width: parent.width }
                    Row {
                        width: parent.width
                        Repeater {
                            model: [{number:show.card.starters,name:qsTr("na starcie"),tint:Theme.snow},{number:show.card.through,name:qsTr("awansuje"),tint:"#5fd67f"},{number:show.card.out,name:qsTr("odpada"),tint:"#f08a7b"}]
                            Column {
                                required property var modelData
                                width: parent.width/3
                                Label { text: modelData.number===undefined ? "" : modelData.number; color: modelData.tint; font.family: Theme.displayFamily; font.pointSize: Theme.display*(show.low ? .8 : 1); font.weight: Theme.displayWeight }
                                Label { text: modelData.name; color: Theme.headerMuted; font.pointSize: Theme.body }
                            }
                        }
                    }
                    Row {
                        width: parent.width; height: Theme.dp(9); spacing: Theme.dp(2)
                        readonly property real share: show.card.starters>0 ? show.card.through/show.card.starters : 1
                        Rectangle { width: parent.width*parent.share; height: parent.height; color: "#5fd67f"; radius: Theme.dp(2) }
                        Rectangle { width: Math.max(0,parent.width*(1-parent.share)-parent.spacing); height: parent.height; color: "#f08a7b"; radius: Theme.dp(2); opacity: .8 }
                    }
                    Words { width: parent.width; text: show.card.text || "" }
                }
            }
        }
    }

    // Every kind of list.
    Component {
        id: tableCard
        Item {
            id: table
            readonly property string kind: show.card.kind || ""
            readonly property bool arrows: kind==="rows" && (show.card.rows || []).some(function(row){return row.change!==undefined || row.fresh})
            readonly property bool scrolled: !!show.slide && show.slide.scrolled
            readonly property bool tall: kind==="teams"
            readonly property var notes: (show.card.rows || []).map(function(row){return String(row.note || (row.place ? "00. miejsce" : "")).length})
            readonly property int longestNote: notes.length ? Math.max.apply(null,notes) : 0
            readonly property real headHeight: head.implicitHeight+(columns.visible ? columns.height : 0)+(words.visible ? words.implicitHeight+Theme.dp(10) : 0)+(extra.visible ? extra.implicitHeight+Theme.dp(10) : 0)+Theme.dp(38)
            readonly property real rowHeight: {
                const free=(show.room-headHeight)/Math.max(1,show.rows.length)
                return scrolled ? Theme.dp(27) : tall ? Math.max(Theme.dp(44),Math.min(Theme.dp(66),free)) : Math.max(Theme.dp(21),Math.min(Theme.dp(kind==="hill" ? 34 : 38),free))
            }
            property real turned: 0 // of the wheel, since the last page
            // A whole list moves, a list shown by parts turns its pages; the viewer reads, so the time stops.
            function scroll(step) {
                if(scrolled){
                    const most=Math.max(0,lines.contentHeight-lines.height)
                    if(most<=0)return
                    if(!glide.running)glide.to=lines.contentY
                    list.touched=true;glide.to=Math.max(0,Math.min(most,glide.to+step*rowHeight*3));glide.restart()
                    return
                }
                if(!show.slide || show.slide.pages<2)return
                turned+=step;if(Math.abs(turned)<.99)return
                const way=turned>0 ? 1 : -1,next=show.slides[show.index+way];turned=0
                if(next && next.number===show.slide.number && show.index>=0){show.held=true;show.go(show.index+way)}
            }
            NumberAnimation { id: glide; target: lines; property: "contentY"; duration: Math.max(1,Theme.motion*1.3); easing.type: Easing.OutCubic }
            Glass {
                anchors { left: parent.left; bottom: parent.bottom }
                width: Math.min(parent.width,Theme.dp(table.kind==="pairs" ? 820 : table.kind==="hill" ? 620 : 720),Math.max(Theme.dp(430),parent.width*(show.narrow ? 1 : .62)))
                height: Math.min(show.room,inner.implicitHeight+Theme.dp(30))
                MouseArea {
                    z: 1; anchors.fill: parent; acceptedButtons: Qt.NoButton; enabled: !show.sample
                    onWheel: function(wheel) {
                        wheel.accepted=true
                        const delta=wheel.angleDelta.y!==0 ? wheel.angleDelta.y/120 : wheel.pixelDelta.y/60
                        if(delta!==0)table.scroll(-delta)
                    }
                }
                Column {
                    id: inner
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.dp(16) }
                    spacing: Theme.dp(8)
                    Head { id: head; width: parent.width }
                    Item { // names of the columns, when they say something
                        id: columns
                        visible: !!show.card.noteName || table.kind==="odds"; width: parent.width; height: visible ? Theme.captionMetrics.height : 0
                        Label { anchors.right: parent.right; anchors.rightMargin: Theme.dp(10); text: show.card.valueName || ""; color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
                        Label { anchors.right: parent.right; anchors.rightMargin: Theme.dp(92); text: show.card.noteName || ""; color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
                    }
                    ListView {
                        id: lines
                        width: parent.width; clip: table.scrolled
                        height: Math.min(contentHeight,Math.max(Theme.dp(60),show.room-table.headHeight))
                        interactive: contentHeight>height+1 && !show.sample; boundsBehavior: Flickable.StopAtBounds
                        onMovementStarted: list.touched=true
                        model: show.rows
                        ScrollBar.vertical: ScrollBar { visible: lines.interactive; policy: ScrollBar.AlwaysOn }
                        delegate: Item {
                            id: cell
                            required property var modelData
                            required property int index
                            width: lines.width-(lines.interactive ? Theme.dp(12) : 0); height: table.rowHeight
                            property real come: 1
                            opacity: come
                            transform: Translate { x: (1-cell.come)*Theme.dp(26) }
                            SequentialAnimation { // one line after another
                                running: Theme.motion>0 && !table.scrolled; 
                                ScriptAction { script: cell.come=0 }
                                PauseAnimation { duration: 90+cell.index*45 }
                                NumberAnimation { target: cell; property: "come"; to: 1; duration: Theme.motion*2; easing.type: Easing.OutCubic }
                            }
                            Loader { anchors.fill: parent; property var row: cell.modelData; sourceComponent: table.kind==="hill" ? pairOfWords : table.kind==="settled" ? settledLine : table.kind==="pairs" ? duel : table.kind==="teams" ? squad : place }
                            Component { id: place; BroadcastRow { entry: row; arrows: table.arrows; compact: table.scrolled || table.rowHeight<Theme.dp(27); noteWidth: table.longestNote ? Math.min(lines.width*.3,Theme.captionMetrics.averageCharacterWidth*1.32*(table.longestNote+1)) : 0; valueWidth: table.kind==="starters" ? 0 : Theme.dp(74) } }
                        }
                    }
                    Column { // two curious bets under the usual ones
                        id: extra
                        visible: (show.card.curious || []).length>0
                        width: parent.width; spacing: Theme.dp(4)
                        Repeater {
                            model: show.card.curious || []
                            Rectangle {
                                required property var modelData
                                width: parent.width; height: Math.max(Theme.dp(30),bet.implicitHeight+Theme.dp(10)); radius: Theme.dp(4); color: Qt.rgba(1,1,1,.09)
                                Label { id: bet; anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(12); width: parent.width-x-price.width-Theme.dp(20); text: modelData.text; color: Theme.snow; wrapMode: Text.WordWrap; font.pointSize: Theme.body }
                                Label { id: price; anchors { right: parent.right; rightMargin: Theme.dp(10); verticalCenter: parent.verticalCenter } text: modelData.value; color: Theme.signal; font.family: Theme.mono; font.pointSize: Theme.body; font.weight: Font.Bold }
                            }
                        }
                    }
                    Words { id: words; width: parent.width; visible: text.length>0; text: show.card.text || ""; font.pointSize: Theme.body }
                }
            }
            Component {
                id: pairOfWords
                Item {
                    Accessible.role: Accessible.StaticText; Accessible.name: row.name+": "+row.value
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Qt.rgba(1,1,1,.10) }
                    Label { x: Theme.dp(14); width: figure.x-x-Theme.dp(8); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.name; color: row.strong ? Theme.snow : Theme.headerMuted; elide: Text.ElideRight; font.pointSize: Theme.body }
                    Label { id: figure; x: parent.width-width-Theme.dp(10); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.value; color: row.strong ? Theme.signal : Theme.snow; font.family: Theme.displayFamily; font.pointSize: row.strong ? Theme.section : Theme.body*1.1; font.weight: Font.Bold }
                }
            }
            Component {
                id: settledLine
                Item {
                    Accessible.role: Accessible.StaticText; Accessible.name: row.text+", "+row.value+", "+(row.hit ? qsTr("sprawdziło się") : qsTr("nie tym razem"))
                    Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } radius: Theme.dp(4); color: row.hit ? "#3830a050" : Qt.rgba(1,1,1,.055) }
                    Label { id: mark; x: Theme.dp(10); width: Theme.dp(112); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.hit ? qsTr("sprawdziło się") : qsTr("nie tym razem"); color: row.hit ? "#7fe29a" : Theme.headerMuted; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                    Label { x: mark.x+mark.width; width: odd.x-x-Theme.dp(8); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.text; elide: Text.ElideRight; color: Theme.snow; font.pointSize: Theme.body }
                    Label { id: odd; x: parent.width-width-Theme.dp(10); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.value; color: row.hit ? Theme.signal : Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.body; font.weight: Font.Bold }
                }
            }
            Component {
                id: duel
                Item {
                    readonly property int chance: row.value===undefined ? 50 : Number(row.value)
                    Accessible.role: Accessible.Row; Accessible.name: row.name+" – "+row.otherName+(row.value===undefined ? "" : ", "+chance+"% : "+(100-chance)+"%")
                    Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } radius: Theme.dp(4); color: Qt.rgba(1,1,1,.055) }
                    readonly property real middle: width/2
                    readonly property real share: Theme.dp(64)
                    Label { x: Theme.dp(8); width: Theme.dp(26); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.number; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                    Image { x: Theme.dp(36); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(24); height: Theme.dp(16); source: row.flag || ""; sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                    BroadcastName { x: Theme.dp(68); width: parent.middle-parent.share-x; height: parent.height; verticalAlignment: Text.AlignVCenter; full: row.name; font.pointSize: Theme.body*.95 }
                    Rectangle { visible: row.value!==undefined; x: parent.middle-parent.share+Theme.dp(6); width: 2*parent.share-Theme.dp(12); height: parent.height*.62; anchors.verticalCenter: parent.verticalCenter; radius: Theme.dp(3); color: Qt.rgba(1,1,1,.14)
                        Rectangle { width: parent.width*chance/100; height: parent.height; radius: Theme.dp(3); color: Theme.signal; opacity: .85 }
                        Label { x: Theme.dp(5); anchors.verticalCenter: parent.verticalCenter; text: chance+"%"; color: chance>25 ? Theme.stadium : Theme.snow; font.pointSize: Theme.caption; font.weight: Font.Bold }
                        Label { anchors { right: parent.right; rightMargin: Theme.dp(5); verticalCenter: parent.verticalCenter } text: (100-chance)+"%"; color: chance>82 ? Theme.stadium : Theme.snow; font.pointSize: Theme.caption; font.weight: Font.Bold } }
                    BroadcastName { x: parent.middle+parent.share; width: parent.width-Theme.dp(68)-x; height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; full: row.otherName; font.pointSize: Theme.body*.95 }
                    Image { x: parent.width-Theme.dp(60); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(24); height: Theme.dp(16); source: row.otherFlag || ""; sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                    Label { x: parent.width-width-Theme.dp(8); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.otherNumber; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                }
            }
            Component {
                id: squad
                Item {
                    Accessible.role: Accessible.Row; Accessible.name: row.name+": "+(row.squad || []).join(", ")
                    Rectangle { anchors { fill: parent; topMargin: Theme.dp(2); bottomMargin: Theme.dp(2) } radius: Theme.dp(4); color: Qt.rgba(1,1,1,.06) }
                    Label { x: Theme.dp(6); width: Theme.dp(30); height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: row.lead; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
                    Image { x: Theme.dp(48); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(48); height: Theme.dp(32); source: row.flag || ""; sourceSize.width: 144; sourceSize.height: 96; fillMode: Image.PreserveAspectFit }
                    Label { id: nation; x: Theme.dp(108); width: Math.min(Theme.dp(168),parent.width*.3); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.name; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.caption; elide: Text.ElideRight }
                    Label { x: nation.x+nation.width+Theme.dp(12); width: parent.width-x-Theme.dp(10); height: parent.height; verticalAlignment: Text.AlignVCenter; text: (row.squad || []).map(function(name){return name.replace(/ /g,"\u00a0")}).join("\u00a0\u00a0·  "); color: Theme.snow; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; font.pointSize: Theme.body*.95 }
                }
            }
        }
    }

    // The viewer always decides: back, stop, on, and out of it.
    Item {
        id: controls
        visible: !show.sample
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: buttons.implicitHeight+Theme.dp(16)
        opacity: show.handy ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        HoverHandler { id: hovering }
        Jump3DGlass { anchors.fill: buttons; anchors.margins: -Theme.dp(8) }
        Row {
            id: buttons
            anchors { right: parent.right; bottom: parent.bottom; margins: Theme.dp(8) }
            spacing: Theme.dp(6)
            Label { anchors.verticalCenter: parent.verticalCenter; leftPadding: Theme.dp(4); rightPadding: Theme.dp(4); text: qsTr("%1 z %2").arg(show.index+1).arg(show.slides.length); color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption; Accessible.name: qsTr("Plansza %1").arg(text) }
            Jump3DButton { objectName: "broadcastWhole"; visible: show.hasLong && !show.narrow; text: show.whole ? qsTr("Pokazuj po 10") : qsTr("Całe listy naraz"); plain: true; hint: qsTr("Jak pokazywać długie listy wyników. Wybór jest zapamiętany."); onClicked: appearance.broadcastWhole=!show.whole }
            Jump3DButton { objectName: "broadcastBack"; text: "‹"; enabled: show.index>0; hint: qsTr("Poprzednia plansza (strzałka w lewo)"); Accessible.name: qsTr("Poprzednia plansza"); onClicked: show.back() }
            Jump3DButton { objectName: "broadcastHold"; text: show.held || list.touched ? qsTr("Wznów") : qsTr("Pauza"); toggled: show.held; hint: qsTr("Zatrzymaj lub wznów przewijanie plansz (spacja)"); onClicked: {if(list.touched){list.touched=false;show.held=false}else show.held=!show.held} }
            Jump3DButton { objectName: "broadcastNext"; text: "›"; hint: qsTr("Następna plansza (strzałka w prawo)"); Accessible.name: qsTr("Następna plansza"); onClicked: show.next() }
            Jump3DButton { objectName: "broadcastSkip"; text: show.part==="before" ? qsTr("Pomiń zapowiedź") : show.part==="between" ? qsTr("Pomiń przegląd") : qsTr("Pomiń podsumowanie"); primary: true; hint: qsTr("Enter lub Esc"); onClicked: show.end(true) }
        }
        Rectangle { // how long this card stays
            anchors { left: buttons.left; right: buttons.right; bottom: parent.bottom; leftMargin: -Theme.dp(4); rightMargin: -Theme.dp(4) }
            height: Theme.dp(2); color: Qt.rgba(1,1,1,.12)
            Rectangle { width: parent.width*show.spent; height: parent.height; color: Theme.signal }
        }
    }
    Row {
        anchors { right: parent.right; top: parent.top }
        spacing: Theme.dp(8); opacity: controls.opacity; visible: opacity>0 && !show.sample
        Item {
            visible: show.part==="before"
            width: kinds.width+Theme.dp(8); height: kinds.height+Theme.dp(8)
            Jump3DGlass { anchors.fill: parent }
            Jump3DChooser {
                id: kinds
                objectName: "broadcastMode"; listName: "broadcastModes"
                anchors.centerIn: parent
                caption: qsTr("Zapowiedź"); current: appearance ? appearance.broadcastMode : 0
                hint: open ? "" : qsTr("Ile mówi zapowiedź. Wybór jest zapamiętany.")
                choices: [
                    {name:qsTr("Telewizyjna"),note:qsTr("Najważniejsze fakty i trochę ciekawostek, około 2 minut")},
                    {name:qsTr("Ze statystykami"),note:qsTr("To samo i więcej liczb: siła zawodników, serie, porównania")},
                    {name:qsTr("Skrót"),note:qsTr("Tylko pogoda, klasyfikacja, faworyt i lista startowa")}]
                onChosen: function(index){if(index===appearance.broadcastMode)return;appearance.broadcastMode=index;show.previewChanged()}
            }
        }
        Jump3DButton { objectName: "broadcastCustomize"; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Dostosuj"); hint: qsTr("Wybierz plansze, tempo, ujęcia i dźwięk"); background: Item { Jump3DGlass { anchors.fill: parent } } onClicked: show.customizeRequested() }
        Jump3DButton { objectName: "broadcastClose"; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Zamknij"); hint: qsTr("Wróć do widoku z tabelami"); background: Item { Jump3DGlass { anchors.fill: parent } } onClicked: show.closeRequested() }
    }
}
