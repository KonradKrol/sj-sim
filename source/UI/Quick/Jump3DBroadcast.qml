import QtQuick 2.15
import QtQuick.Controls 2.15

// The television programme over the 3D picture: cards before the event, between the rounds and after the
// end. They go on by themselves like on air; only the keys turn, stop or skip them.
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
    signal finished(string part,bool skipped)
    signal shown(var card)            // a new card or the next page of it: the picture may follow
    signal previewChanged()           // another kind of preview was chosen
    signal customizeRequested()
    property bool controlsShown: true // the pointer has just moved
    property bool greeting: false     // the first seconds of a part tell which keys there are
    Timer { id: greeted; interval: 6000; onTriggered: show.greeting=false }
    // The graphics come in by parts: first the label, then its band, then the figures.
    property real come: 1
    property real leave: 0
    function phase(from,to) {const t=Math.max(0,Math.min(1,(come-from)/(to-from)));return 1-Math.pow(1-t,3)}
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
            else list.push({card:card,number:i,from:0,count:all,page:1,pages:1,seconds:per>0 && all>per ? Math.max(8,all*(card.kind==="rows" ? .42 : .3)) : Number(card.seconds || card.pageSeconds || 6),scrolled:all>Math.max(10,per)})
        }
        return list
    }
    function start(name,list) {
        part=name;cards=list || [];held=false;slides=cut()
        if(!slides.length){active=false;slide=null;index=-1;finished(name,false);return false}
        active=true;index=0;slide=slides[0];enter(false);clock.restart();shown(slides[0].card);greeting=!sample;greeted.restart();fresh.restart()
        return true
    }
    function enter(page) {change.stop();leave=0;entrance.stop();if(Theme.motion===0){come=1;return}entrance.from=page ? .42 : 0;entrance.restart()}
    function go(to) {
        if(!active)return
        if(to>=slides.length){if(!sample){end(false);return}to=0;if(slides.length<2){clock.restart();return}}
        to=Math.max(0,to);if(to===index)return
        const turned=slides[to].number===slides[index].number
        index=to;clock.stop()
        if(Theme.motion===0 || turned){slide=slides[to];enter(turned);clock.restart()}else change.restart()
        shown(slides[to].card)
    }
    function turnTo(to) {if(active && to>=0 && to<slides.length){index=to;slide=slides[to];list.touched=false;enter(false);clock.restart()}} // at once
    function next() {go(index+1)}
    function back() {go(index-1)}
    function end(skipped) {
        if(!active)return
        active=false;clock.stop();change.stop();finished(part,!!skipped)
    }
    function close() {active=false;clock.stop();change.stop()}
    // A key pressed for something else a moment earlier does not throw the programme away.
    Timer { id: fresh; interval: 900 }
    function key(event) {
        if(!active)return false
        const once=!event.isAutoRepeat
        if(event.key===Qt.Key_Right || event.key===Qt.Key_PageDown)next()
        else if(event.key===Qt.Key_Left || event.key===Qt.Key_PageUp)back()
        else if(event.key===Qt.Key_Space){if(once)held=!held}
        else if(event.key===Qt.Key_Return || event.key===Qt.Key_Enter || event.key===Qt.Key_Escape){if(once && !fresh.running)end(true)}
        else if((event.key===Qt.Key_Down || event.key===Qt.Key_Up) && body.item && body.item.scroll)body.item.scroll(event.key===Qt.Key_Down ? 1 : -1)
        else return false
        return true
    }
    onWholeChanged: if(active) {
        const number=slides[index].number;slides=cut()
        let at=0;while(at<slides.length-1 && slides[at].number<number)++at
        index=at;slide=slides[at];clock.restart()
    }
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
        NumberAnimation { target: show; property: "leave"; from: 0; to: 1; duration: Theme.motion*1.3; easing.type: Easing.InCubic }
        ScriptAction { script: {show.slide=show.slides[show.index];list.touched=false;show.leave=0;show.come=0;entrance.from=0;entrance.restart();clock.restart()} }
    }
    NumberAnimation { id: entrance; target: show; property: "come"; to: 1; duration: Theme.motion*6*(1-from) }

    // A band with slanted ends, the shape of the whole programme.
    component Slab: Item {
        id: slab
        property color tint: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.90)
        property real lean: .22
        Rectangle { anchors.fill: parent; color: slab.tint; antialiasing: true; transform: Matrix4x4 { matrix: Qt.matrix4x4(1,-slab.lean,0,slab.lean*slab.height/2, 0,1,0,0, 0,0,1,0, 0,0,0,1) } }
    }
    // Shows its content from the left to the right while it comes in.
    component Wipe: Item {
        id: wipe
        property real from: 0
        property real to: .5
        default property alias content: inside.data
        clip: show.come<1 || show.leave>0
        Item { id: inside; width: wipe.full; height: parent.height }
        property real full: 100
        width: full*show.phase(from,to)+(show.come<1 ? 0 : Theme.dp(24))
    }
    component Picture: Image { property real tall: Theme.dp(18); width: source.toString().length ? tall*1.5 : 0; height: tall; visible: source.toString().length>0; sourceSize.width: 144; sourceSize.height: 96; fillMode: Image.PreserveAspectFit }
    component Big: Label { color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.title; font.weight: Theme.displayWeight }
    // Short words are never cut, only those longer than their place. They are measured apart: the implicit
    // width of a text that has once been cut is the one of what was left.
    component Measured: TextMetrics { property Item label; font: label.font; text: label.text; readonly property real needed: Math.ceil(advanceWidth)+2 }
    component Quiet: Label { id: quiet; property real most: 1e5; readonly property Measured measured: Measured { label: quiet } width: Math.min(measured.needed,most); elide: Text.ElideRight; color: Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption }
    component Words: Label { color: Theme.snow; wrapMode: Text.WordWrap; font.family: Theme.bodyFamily; font.pointSize: Theme.body*1.04 }
    // The label over every band: what is shown, and a quiet word beside it.
    component Tag: Item {
        id: tag
        property string title: show.card.title || ""
        property string subtitle: show.card.subtitle || ""
        property string side: show.slide && show.slide.pages>1 ? (show.slide.count>1 ? (show.slide.from+1)+"–" : "")+(show.slide.from+show.slide.count) : ""
        property string flag: ""
        property real most: show.wide
        height: named.implicitHeight+Theme.dp(8); width: first.full+(second.visible ? second.full : 0)
        Wipe {
            id: first
            from: 0; to: .30; full: Math.min(tag.most,namedSize.needed+colours.width+(colours.visible ? Theme.dp(10) : 0)+Theme.dp(34)); height: parent.height
            Slab { width: first.full-Theme.dp(8); x: Theme.dp(4); height: parent.height; tint: Theme.signal }
            Picture { id: colours; x: Theme.dp(17); anchors.verticalCenter: parent.verticalCenter; source: tag.flag }
            Measured { id: namedSize; label: named }
            Label { id: named; x: Theme.dp(17)+(colours.visible ? colours.width+Theme.dp(10) : 0); width: Math.min(namedSize.needed,first.full-x-Theme.dp(14)); anchors.verticalCenter: parent.verticalCenter; text: tag.title; elide: Text.ElideRight; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section*1.06; font.weight: Theme.displayWeight; font.capitalization: Font.AllUppercase; Accessible.role: Accessible.Heading }
        }
        Wipe {
            id: second
            readonly property string text: tag.subtitle+(tag.subtitle.length && tag.side.length ? "   " : "")+tag.side
            visible: text.length>0; x: first.full-Theme.dp(8); from: .16; to: .42; full: Math.min(tag.most-first.full,besideSize.needed+Theme.dp(34)); height: parent.height
            Slab { x: Theme.dp(4); width: second.full-Theme.dp(8); height: parent.height }
            Measured { id: besideSize; label: beside }
            Label { id: beside; x: Theme.dp(17); width: second.full-x-Theme.dp(14); anchors.verticalCenter: parent.verticalCenter; text: second.text; elide: Text.ElideRight; color: Theme.snow; font.family: Theme.bodyFamily; font.pointSize: Theme.caption }
        }
    }
    // A number and what it is, one beside another.
    component Cells: Row {
        id: cells
        property var entries: []
        property real from: .40
        property bool large: false
        spacing: Theme.dp(large ? 34 : 26)
        Repeater {
            model: cells.entries
            Column {
                required property var modelData
                required property int index
                opacity: show.phase(cells.from+index*.07,cells.from+index*.07+.3)
                transform: Translate { y: (1-show.phase(cells.from+index*.07,cells.from+index*.07+.3))*Theme.dp(14) }
                Row {
                    spacing: Theme.dp(7)
                    Rectangle { visible: !!modelData.mark; anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(5); height: figure.height*.62; color: show.ink(modelData.mark) }
                    Big { id: figure; text: modelData.value; font.pointSize: cells.large ? Theme.title*(show.low ? .95 : 1.2) : Theme.title*.82 }
                }
                Quiet { text: modelData.name || ""; most: Theme.dp(230) }
            }
        }
    }
    function ink(mark) {return mark==="record" ? Theme.signal : mark==="hs" ? "#f08a7b" : "#8fd0ff"}
    component Portrait: Item {
        property real size: Theme.dp(150)
        readonly property bool present: picture.status===Image.Ready
        width: present ? size*.8 : 0; height: size; visible: present; clip: true
        Image { id: picture; anchors.fill: parent; source: show.card.photo || ""; sourceSize.height: 420; fillMode: Image.PreserveAspectCrop; verticalAlignment: Image.AlignTop }
    }

    Item {
        id: stage
        width: show.wide; height: (show.sample ? show.height : show.height-Theme.dp(show.low ? 8 : 26))/show.size
        scale: show.size; transformOrigin: Item.TopLeft
        opacity: 1-show.leave*show.leave
        transform: Translate { x: -show.leave*Theme.dp(70) }
        Loader {
            id: body
            anchors.fill: parent
            sourceComponent: !show.slide ? null : ({title:titleCard,next:titleCard,fact:factCard,person:personCard,weather:weatherCard,calendar:calendarCard,field:fieldCard,hill:hillCard,battle:battleCard,view:viewCard})[show.card.kind] || tableCard
        }
    }

    // The opening: where and what.
    Component {
        id: titleCard
        Item {
            Tag { id: what; y: place.y-height; title: show.card.kind==="next" ? show.card.title : show.card.event || "" }
            Wipe {
                id: place
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .12; to: .62
                full: Math.min(parent.width,Math.max(town.implicitWidth+colours.width+Theme.dp(64),line.implicitWidth+Theme.dp(50),Theme.dp(420))); height: texts.implicitHeight+Theme.dp(22)
                Slab { x: Theme.dp(10); width: place.full-Theme.dp(20); height: parent.height }
                Column {
                    id: texts
                    x: Theme.dp(26); width: place.full-Theme.dp(50); anchors.verticalCenter: parent.verticalCenter
                    Row {
                        width: parent.width; spacing: Theme.dp(14)
                        Picture { id: colours; tall: Theme.dp(34); anchors.verticalCenter: parent.verticalCenter; source: show.card.flag || "" }
                        Big { id: town; width: Math.min(implicitWidth,parent.width-colours.width-parent.spacing); text: show.card.kind==="next" ? show.card.name || "" : show.card.title || ""; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.heading; font.pointSize: show.low ? Theme.title*1.3 : Theme.display*1.06; Accessible.role: Accessible.Heading }
                    }
                    Words { id: line; opacity: show.phase(.5,.85); width: Math.min(implicitWidth,parent.width); visible: text.length>0; text: (show.card.kind==="next" && show.card.event ? show.card.event+"  ·  " : "")+(show.card.note || "") }
                    Label { width: parent.width; opacity: show.phase(.6,.95); visible: text.length>0; text: show.card.tables || ""; color: Theme.signal; elide: Text.ElideRight; font.pointSize: Theme.caption; font.weight: Font.DemiBold }
                }
            }
        }
    }

    // Only the picture; a forerunner is named, so that nobody takes the jump for a part of the event.
    Component { id: viewCard; Item { Tag { visible: title.length>0; anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6) } } }

    // The hill: three figures and its line, drawn from the beam to the end.
    Component {
        id: hillCard
        Item {
            id: hillRoot
            readonly property bool drawn: (show.card.line || []).length>0 && show.wide>Theme.dp(560)
            Tag { y: band.y-height; flag: show.card.flag || "" }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .55
                full: Math.min(parent.width,figures.implicitWidth+(hillRoot.drawn ? shape.width+Theme.dp(40) : 0)+Theme.dp(64)); height: Theme.dp(hillRoot.drawn ? 138 : 92)
                Slab { x: Theme.dp(14); width: band.full-Theme.dp(28); height: parent.height }
                Cells { id: figures; x: Theme.dp(36); anchors.verticalCenter: parent.verticalCenter; large: true; entries: show.card.rows || [] }
                Canvas {
                    id: shape
                    visible: hillRoot.drawn
                    x: band.full-width-Theme.dp(34); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(300); height: parent.height-Theme.dp(18)
                    readonly property real step: show.phase(.38,1)
                    onStepChanged: requestPaint()
                    onVisibleChanged: requestPaint()
                    Component.onCompleted: requestPaint()
                    onPaint: {
                        const c=getContext("2d");c.reset();const run=show.card.run || [],line=show.card.line || [];if(!line.length)return
                        const all=run.concat(line);let left=1e9,right=-1e9,low=1e9,high=-1e9
                        all.forEach(function(p){left=Math.min(left,p[0]);right=Math.max(right,p[0]);low=Math.min(low,p[1]);high=Math.max(high,p[1])})
                        const k=Math.min((width-12)/(right-left),(height-16)/(high-low)),X=function(x){return 6+(width-12-(right-left)*k)/2+(x-left)*k},Y=function(y){return 8+(high-y)*k}
                        const path=function(points){points.forEach(function(p,i){if(i)c.lineTo(X(p[0]),Y(p[1]));else c.moveTo(X(p[0]),Y(p[1]))})}
                        const until=all.slice(0,Math.max(2,Math.round(all.length*step)))
                        c.lineJoin="round";c.lineCap="round"
                        const upper=until.slice(0,run.length),lower=until.slice(run.length)
                        c.strokeStyle="#ffffff";c.lineWidth=Math.max(2,Theme.dp(3));c.beginPath();path(upper);c.stroke();if(lower.length>1){c.beginPath();path(lower);c.stroke()}
                        const now=until[until.length-1];(show.card.marks || []).forEach(function(m){if(m.x>now[0])return;c.fillStyle=show.ink(m.kind);c.beginPath();c.arc(X(m.x),Y(m.y),Theme.dp(m.kind==="record" ? 5.5 : 4.5),0,7);c.fill()})
                    }
                }
            }
        }
    }

    // Wind and beam in three figures; the arrow shows how it blows against the jump.
    Component {
        id: weatherCard
        Item {
            Tag { y: band.y-height; subtitle: show.card.note || "" }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .5
                full: Math.min(parent.width,figures.x+figures.implicitWidth+Theme.dp(44)); height: Theme.dp(96)
                Slab { x: Theme.dp(10); width: band.full-Theme.dp(20); height: parent.height }
                Item {
                    id: compass
                    x: Theme.dp(30); anchors.verticalCenter: parent.verticalCenter
                    visible: !!show.card.known && speed>=.15
                    width: visible ? Theme.dp(72) : 0; height: Theme.dp(72)
                    readonly property real head: Number(show.card.head || 0)
                    readonly property real cross: Number(show.card.cross || 0)
                    readonly property real speed: Math.sqrt(head*head+cross*cross)
                    readonly property color tint: head>0 ? "#c6ec62" : "#ff9a86"
                    Accessible.ignored: true
                    // A wind under the skis blows up the hill, against the jump.
                    rotation: Math.atan2(cross,head)*180/Math.PI*show.phase(.3,.95)
                    Repeater { // three arrows that run the way the wind blows
                        model: 3
                        Item {
                            required property int index
                            width: parent.width; height: Theme.dp(16); y: Theme.dp(8)+index*Theme.dp(20); opacity: .35+.65*Math.abs(Math.sin(flow.turn*Math.PI-index*.9))
                            Rectangle { x: parent.width/2-width+Theme.dp(2); width: Theme.dp(26); height: Theme.dp(6); color: compass.tint; rotation: -35; antialiasing: true; transformOrigin: Item.Right }
                            Rectangle { x: parent.width/2-Theme.dp(2); width: Theme.dp(26); height: Theme.dp(6); color: compass.tint; rotation: 35; antialiasing: true; transformOrigin: Item.Left }
                        }
                    }
                    QtObject { id: flow; property real turn: 0 }
                    NumberAnimation { target: flow; property: "turn"; from: 1; to: 0; duration: Math.max(700,1900-compass.speed*300); loops: Animation.Infinite; running: compass.visible && show.active && Theme.motion>0 }
                }
                Cells { id: figures; x: compass.visible ? compass.x+compass.width+Theme.dp(26) : Theme.dp(34); anchors.verticalCenter: parent.verticalCenter; large: true; entries: show.card.rows || [] }
            }
        }
    }

    // The season as a line with its stops; today is the bright one.
    Component {
        id: calendarCard
        Item {
            Tag { y: band.y-height; subtitle: show.card.count || "" }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .6; full: parent.width; height: Theme.dp(112)
                Slab { x: Theme.dp(12); width: band.full-Theme.dp(24); height: parent.height }
                Item {
                    id: stops
                    x: Theme.dp(34); width: band.full-Theme.dp(68); height: parent.height
                    readonly property var chosen: {const rows=show.card.rows || [],most=Math.max(3,Math.floor(width/Theme.dp(150)));if(rows.length<=most)return rows;const now=Math.max(0,rows.findIndex(function(row){return row.when==="now"}));const from=Math.max(0,Math.min(rows.length-most,now-Math.floor(most/2)));return rows.slice(from,from+most)}
                    readonly property real part: width/Math.max(1,chosen.length)
                    readonly property int today: Math.max(0,chosen.findIndex(function(row){return row.when==="now"}))
                    Rectangle { y: Theme.dp(22); width: parent.width*show.phase(.3,.9); height: Theme.dp(3); color: Qt.rgba(1,1,1,.25) }
                    Rectangle { y: Theme.dp(22); width: (stops.today*stops.part+Theme.dp(7))*show.phase(.3,.9); height: Theme.dp(3); color: Theme.signal }
                    Repeater {
                        model: stops.chosen
                        Item {
                            required property var modelData
                            required property int index
                            readonly property bool now: modelData.when==="now"
                            x: index*stops.part; width: stops.part-Theme.dp(12); height: stops.height; opacity: show.phase(.34+index*.07,.62+index*.07)
                            Rectangle { width: Theme.dp(parent.now ? 20 : 12); height: width; radius: width/2; x: Theme.dp(8)-width/2; y: Theme.dp(23.5)-height/2; color: parent.now || modelData.when==="past" ? Theme.signal : "#8fa3b8"; border.width: parent.now ? Theme.dp(4) : 0; border.color: Theme.snow }
                            Quiet { x: Theme.dp(22); y: 0; text: parent.now ? qsTr("dziś") : modelData.date || ""; color: parent.now ? Theme.signal : Theme.headerMuted; font.weight: parent.now ? Font.Bold : Font.Normal }
                            Row {
                                id: town
                                y: Theme.dp(40); width: parent.width; spacing: Theme.dp(8)
                                Picture { id: colours; tall: Theme.dp(17); anchors.verticalCenter: parent.verticalCenter; source: modelData.flag || "" }
                                Big { width: parent.width-colours.width-parent.spacing; text: modelData.hill; elide: Text.ElideRight; font.pointSize: Theme.section*(parent.parent.now ? 1.14 : .96) }
                            }
                            Quiet { y: town.y+town.height; most: parent.width; color: Theme.snow; text: modelData.winner ? "1. "+modelData.winner : modelData.team ? qsTr("drużynowo") : "" }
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
            Tag { y: band.y-height }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .5; full: Math.min(parent.width,Theme.dp(620)); height: Theme.dp(108)
                readonly property real share: show.card.starters>0 ? show.card.through/show.card.starters : 1
                Slab { x: Theme.dp(12); width: band.full-Theme.dp(24); height: parent.height }
                Cells { x: Theme.dp(34); y: Theme.dp(12); large: true; entries: [{value:String(show.card.starters || 0),name:qsTr("na starcie")},{value:String(show.card.through || 0),name:qsTr("w konkursie")},{value:String(show.card.out || 0),name:qsTr("bez awansu")}] }
                Rectangle { x: Theme.dp(30); y: parent.height-Theme.dp(16); width: (band.full-Theme.dp(62))*show.phase(.4,1); height: Theme.dp(6); color: "#f08a7b"
                    Rectangle { width: parent.width*band.share; height: parent.height; color: "#5fd67f" } }
            }
        }
    }

    // Two or three in a fight for a place, side by side.
    Component {
        id: battleCard
        Item {
            id: fight
            readonly property var men: (show.card.rows || []).slice(0,show.narrow ? 3 : 4)
            Tag { y: band.y-height }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .55; full: Math.min(parent.width,fight.men.length*Theme.dp(300)+Theme.dp(50)); height: people.height+Theme.dp(26)+(more.visible ? more.implicitHeight+Theme.dp(8) : 0)
                Slab { x: Theme.dp(12); width: band.full-Theme.dp(24); height: parent.height }
                Row {
                    id: people
                    x: Theme.dp(34); y: Theme.dp(13); width: band.full-Theme.dp(64); height: Theme.dp(66)
                    Repeater {
                        model: fight.men
                        Item {
                            required property var modelData
                            required property int index
                            width: people.width/Math.max(1,fight.men.length); height: people.height
                            opacity: show.phase(.36+index*.12,.66+index*.12); transform: Translate { x: (1-opacity)*Theme.dp(40) }
                            Big { id: at; width: Theme.dp(42); text: modelData.lead+"."; color: modelData.leader ? Theme.signal : Theme.snow; anchors.verticalCenter: parent.verticalCenter; font.pointSize: Theme.title }
                            Column {
                                x: at.width; width: parent.width-x-Theme.dp(14); anchors.verticalCenter: parent.verticalCenter
                                Row { width: parent.width; spacing: Theme.dp(8)
                                    Picture { id: colours; tall: Theme.dp(15); anchors.verticalCenter: parent.verticalCenter; source: modelData.flag || "" }
                                    Big { width: parent.width-colours.width-parent.spacing; elide: Text.ElideRight; text: show.surname(modelData); font.pointSize: Theme.section } }
                                Row { spacing: Theme.dp(10)
                                    Big { id: sum; text: modelData.value; font.pointSize: Theme.section*1.15; color: Theme.signal }
                                    Quiet { anchors.baseline: sum.baseline; text: index>0 && modelData.gap ? modelData.gap : qsTr("pkt") } }
                            }
                        }
                    }
                }
                Words { id: more; visible: !show.card.brief && text.length>0; x: people.x; y: people.y+people.height+Theme.dp(6); width: people.width; text: show.card.text || ""; font.pointSize: Theme.body; opacity: show.phase(.6,1) }
            }
        }
    }
    function surname(entry) {const name=String(entry.name || ""),cut=name.indexOf(" ");return entry.whole || cut<0 ? name : name.slice(cut+1)}

    // One number that says something.
    Component {
        id: factCard
        Item {
            id: fact
            readonly property bool named: !!show.card.name
            Tag { y: band.y-height }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .55
                readonly property real most: Math.min(parent.width,Theme.dp(860))
                full: Math.min(most,number.width+Math.max(who.visible ? who.implicitWidth : 0,unit.width,sentence.visible ? sentence.width : 0)+face.width+Theme.dp(104)); height: Math.max(Theme.dp(96),words.implicitHeight+Theme.dp(26),face.height)
                Slab { x: Theme.dp(12); width: band.full-Theme.dp(24); height: parent.height }
                Portrait { id: face; x: Theme.dp(26); size: Theme.dp(112); anchors.bottom: parent.bottom }
                Big { id: number; x: face.width+Theme.dp(34); anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth,band.most*.42); visible: text.length>0; text: show.card.figure || ""; color: Theme.signal; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.section; font.pointSize: Theme.display*(show.low ? .8 : 1.02); scale: .6+.4*show.phase(.3,.7); opacity: show.phase(.3,.6); transformOrigin: Item.Left }
                Column {
                    id: words
                    x: number.x+(number.visible ? number.width+Theme.dp(24) : 0); anchors.verticalCenter: parent.verticalCenter; spacing: Theme.dp(2)
                    readonly property real most: band.most-x-Theme.dp(34)
                    Row {
                        id: who
                        visible: fact.named; spacing: Theme.dp(11); opacity: show.phase(.42,.75); transform: Translate { x: (1-who.opacity)*Theme.dp(30) }
                        Picture { tall: Theme.dp(22); anchors.verticalCenter: parent.verticalCenter; source: show.card.flag || "" }
                        Big { id: fullName; readonly property Measured measured: Measured { label: fullName } width: Math.min(measured.needed,words.most-Theme.dp(44)); elide: Text.ElideRight; text: show.card.name || ""; font.pointSize: Theme.title*.86 }
                    }
                    Measured { id: unitSize; label: unit }
                    Label { id: unit; width: Math.min(unitSize.needed,words.most); font.family: Theme.bodyFamily; visible: text.length>0; opacity: show.phase(.5,.85); text: show.card.unit || ""; color: fact.named ? Theme.headerMuted : Theme.snow; elide: Text.ElideRight; font.pointSize: fact.named ? Theme.body*1.1 : Theme.section; font.weight: fact.named ? Font.Normal : Font.DemiBold }
                    Words { id: sentence; width: Math.min(implicitWidth,Math.min(words.most,Theme.dp(560))); visible: !show.card.brief && text.length>0; opacity: show.phase(.58,.95); text: show.card.text || ""; font.pointSize: Theme.body }
                }
            }
        }
    }

    // Somebody worth a band of their own.
    Component {
        id: personCard
        Item {
            id: person
            readonly property var form: show.card.form || []
            readonly property int old: form.filter(function(x){return !x.recent}).length
            readonly property bool split: old>0 && old<form.length
            Tag { y: band.y-height }
            Wipe {
                id: band
                anchors.bottom: parent.bottom; anchors.bottomMargin: Theme.dp(6); from: .10; to: .55
                full: Math.min(parent.width,Math.max(Theme.dp(520),name.x+Math.max(name.implicitWidth,lower.implicitWidth)+(price.visible ? price.width+Theme.dp(40) : 0)+Theme.dp(48))); height: lower.y+lower.height+Theme.dp(16)
                Slab { x: Theme.dp(14); width: band.full-Theme.dp(28); height: parent.height }
                Portrait { id: face; x: Theme.dp(28); size: Math.min(band.height,Theme.dp(170)); anchors.bottom: parent.bottom }
                Row {
                    id: name
                    x: face.width+Theme.dp(36); y: Theme.dp(12); spacing: Theme.dp(12); opacity: show.phase(.3,.6); transform: Translate { x: (1-name.opacity)*Theme.dp(40) }
                    Rectangle { visible: !!show.card.number; width: Theme.dp(34); height: width; color: Theme.snow; anchors.verticalCenter: parent.verticalCenter
                        Label { anchors.centerIn: parent; text: show.card.number || ""; color: Theme.stadium; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight } }
                    Picture { tall: Theme.dp(26); anchors.verticalCenter: parent.verticalCenter; source: show.card.flag || "" }
                    Big { text: show.card.name || ""; id: athlete; readonly property Measured measured: Measured { label: athlete } width: Math.min(measured.needed,person.width-face.width-Theme.dp(190)); elide: Text.ElideRight; font.pointSize: Theme.title*1.12 }
                }
                Row {
                    id: lower
                    x: name.x; y: name.y+name.height+Theme.dp(8); spacing: Theme.dp(30)
                    // The latest places, the newest on the right; when they got better, the better ones stand apart.
                    Row {
                        visible: person.form.length>0; spacing: Theme.dp(5)
                        Repeater {
                            model: person.form
                            Item {
                                required property var modelData
                                required property int index
                                readonly property bool bright: person.split ? modelData.recent : modelData.place>0 && modelData.place<=3
                                readonly property bool first: index===0 || (person.split && index===person.old)
                                width: Theme.dp(58)+(person.split && index===person.old ? Theme.dp(34) : 0); height: Theme.dp(70); opacity: show.phase(.4+index*.06,.66+index*.06)
                                Label { visible: person.split && index===person.old; y: Theme.dp(20); x: Theme.dp(7); text: "›"; color: Theme.signal; font.family: Theme.displayFamily; font.pointSize: Theme.title; font.weight: Theme.displayWeight }
                                Quiet { x: parent.width-Theme.dp(58); text: !parent.first ? "" : !person.split ? show.card.formName || "" : modelData.recent ? qsTr("ostatnio") : qsTr("wcześniej"); color: parent.bright && person.split ? Theme.signal : Theme.headerMuted }
                                Rectangle { x: parent.width-Theme.dp(58); y: Theme.dp(19); width: Theme.dp(54); height: Theme.dp(32); color: parent.bright ? Theme.signal : Qt.rgba(1,1,1,.13)
                                    Label { anchors.centerIn: parent; text: modelData.place>0 ? modelData.place+"." : "–"; color: parent.parent.bright ? Theme.stadium : Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Font.Bold } }
                                Quiet { x: parent.width-Theme.dp(58); y: Theme.dp(53); most: Theme.dp(56); text: modelData.hill || ""; font.pointSize: Theme.caption-2.4 }
                            }
                        }
                    }
                    Cells { anchors.verticalCenter: parent.verticalCenter; entries: show.card.stats || []; from: .6 }
                }
                Column {
                    id: price
                    visible: !!show.card.figure; width: Theme.dp(show.card.rise ? 190 : 130); x: band.full-width-Theme.dp(44); anchors.verticalCenter: parent.verticalCenter; opacity: show.phase(.5,.8); scale: .7+.3*show.phase(.5,.8)
                    Big { width: parent.width; horizontalAlignment: Text.AlignRight; text: show.card.figure || ""; color: show.card.rise ? "#5fd67f" : Theme.signal; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.section; font.pointSize: Theme.display*.86 }
                    Quiet { anchors.right: parent.right; most: parent.width; text: show.card.unit || "" }
                }
            }
        }
    }

    // Every kind of list: a tower at the side of the picture.
    Component {
        id: tableCard
        Item {
            id: table
            readonly property string kind: show.card.kind || ""
            readonly property bool arrows: kind==="rows" && (show.card.rows || []).some(function(row){return row.change!==undefined || row.fresh})
            readonly property bool scrolled: !!show.slide && show.slide.scrolled
            readonly property bool tall: kind==="teams"
            // A long start list stands in two columns, so that all of it takes two or three screens.
            readonly property bool twice: kind==="starters" && !scrolled && show.rows.length>13 && parent.width>Theme.dp(600)
            readonly property var entries: {if(!twice)return show.rows;const half=Math.ceil(show.rows.length/2);return show.rows.slice(0,half).map(function(row,i){return {left:row,right:show.rows[i+half] || null}})}
            readonly property var notes: (show.card.rows || []).map(function(row){return String(row.note || (row.place ? "00. miejsce" : "")).length})
            readonly property int longestNote: notes.length ? Math.max.apply(null,notes) : 0
            readonly property real headHeight: head.height+(columns.visible ? columns.height : 0)+(extra.visible ? extra.implicitHeight+Theme.dp(8) : 0)+Theme.dp(18)
            readonly property real rowHeight: {
                const free=(show.room-headHeight)/Math.max(1,entries.length)
                return scrolled ? Theme.dp(27) : tall ? Math.max(Theme.dp(44),Math.min(Theme.dp(66),free)) : Math.max(Theme.dp(21),Math.min(Theme.dp(39),free))
            }
            readonly property real side: Math.min(parent.width,Theme.dp(tall ? 1020 : twice ? 860 : kind==="pairs" ? 820 : 720),Math.max(Theme.dp(430),parent.width*(show.narrow ? 1 : tall ? .92 : twice ? .72 : .60)))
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
            Column {
                id: inner
                anchors { left: parent.left; bottom: parent.bottom; bottomMargin: Theme.dp(4) }
                width: table.side; spacing: 0
                Tag { id: head; most: inner.width }
                Item { // names of the columns, when they say something
                    id: columns
                    visible: !!show.card.noteName || table.kind==="odds"; width: parent.width; height: visible ? Theme.captionMetrics.height+Theme.dp(6) : 0; opacity: show.phase(.3,.6)
                    Rectangle { anchors.fill: parent; color: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.90) }
                    Quiet { anchors { right: parent.right; rightMargin: Theme.dp(10); verticalCenter: parent.verticalCenter } text: show.card.valueName || ""; font.pointSize: Theme.caption-1 }
                    Quiet { anchors { right: parent.right; rightMargin: Theme.dp(92); verticalCenter: parent.verticalCenter } text: show.card.noteName || ""; font.pointSize: Theme.caption-1 }
                }
                ListView {
                    id: lines
                    width: parent.width; clip: table.scrolled
                    height: Math.min(contentHeight,Math.max(Theme.dp(60),show.room-table.headHeight))
                    interactive: contentHeight>height+1 && !show.sample; boundsBehavior: Flickable.StopAtBounds
                    onMovementStarted: list.touched=true
                    model: table.entries
                    ScrollBar.vertical: ScrollBar { visible: lines.interactive; policy: ScrollBar.AlwaysOn }
                    MouseArea {
                        z: 1; width: lines.width; height: lines.height; y: lines.contentY; acceptedButtons: Qt.NoButton; enabled: !show.sample
                        onWheel: function(wheel) {
                            wheel.accepted=true
                            const delta=wheel.angleDelta.y!==0 ? wheel.angleDelta.y/120 : wheel.pixelDelta.y/60
                            if(delta!==0)table.scroll(-delta)
                        }
                    }
                    delegate: Item {
                        id: cell
                        required property var modelData
                        required property int index
                        // One line after another unrolls from the left.
                        readonly property real open: table.scrolled ? 1 : show.phase(.24+.5*index/Math.max(8,lines.count),.50+.5*index/Math.max(8,lines.count))
                        width: lines.width-(lines.interactive ? Theme.dp(12) : 0); height: table.rowHeight; opacity: Math.min(1,open*2)
                        Item {
                            width: parent.width*cell.open; height: parent.height; clip: cell.open<1
                            Rectangle { anchors { fill: parent; bottomMargin: 1 } color: Qt.rgba(Theme.stadium.r*.5,Theme.stadium.g*.5,Theme.stadium.b*.5,.90) }
                            Loader { width: cell.width; height: cell.height; property var row: cell.modelData; sourceComponent: table.twice ? couple : table.kind==="settled" ? settledLine : table.kind==="pairs" ? duel : table.kind==="teams" ? squad : place }
                        }
                        Component {
                            id: couple
                            Row {
                                id: both
                                property var pair: row
                                BroadcastRow { width: parent.width/2; height: parent.height; entry: both.pair.left; compact: true; noteWidth: table.longestNote ? Theme.captionMetrics.averageCharacterWidth*1.32*(table.longestNote+1) : 0; valueWidth: 0 }
                                BroadcastRow { visible: !!both.pair.right; width: parent.width/2; height: parent.height; entry: both.pair.right || ({}); compact: true; noteWidth: table.longestNote ? Theme.captionMetrics.averageCharacterWidth*1.32*(table.longestNote+1) : 0; valueWidth: 0 }
                            }
                        }
                        Component { id: place; BroadcastRow { entry: row; arrows: table.arrows; compact: table.scrolled || table.rowHeight<Theme.dp(27); noteWidth: table.longestNote ? Math.min(lines.width*.3,Theme.captionMetrics.averageCharacterWidth*1.32*(table.longestNote+1)) : 0; valueWidth: table.kind==="starters" ? 0 : Theme.dp(74) } }
                    }
                }
                Column { // two curious bets under the usual ones
                    id: extra
                    visible: (show.card.curious || []).length>0
                    width: parent.width; topPadding: Theme.dp(6); spacing: Theme.dp(3); opacity: show.phase(.7,1)
                    Repeater {
                        model: show.card.curious || []
                        Slab {
                            required property var modelData
                            x: Theme.dp(4); width: parent.width-Theme.dp(8); height: Math.max(Theme.dp(30),bet.implicitHeight+Theme.dp(10))
                            Label { id: bet; anchors.verticalCenter: parent.verticalCenter; x: Theme.dp(16); width: parent.width-x-price.width-Theme.dp(26); text: modelData.text; color: Theme.snow; wrapMode: Text.WordWrap; font.pointSize: Theme.body }
                            Big { id: price; anchors { right: parent.right; rightMargin: Theme.dp(14); verticalCenter: parent.verticalCenter } text: modelData.value; color: Theme.signal; font.pointSize: Theme.section }
                        }
                    }
                }
            }
            Component {
                id: settledLine
                Item {
                    Accessible.role: Accessible.StaticText; Accessible.name: row.text+", "+row.value+", "+(row.hit ? qsTr("sprawdziło się") : qsTr("nie tym razem"))
                    Rectangle { width: Theme.dp(6); height: parent.height-1; color: row.hit ? "#5fd67f" : Qt.rgba(1,1,1,.2) }
                    Label { id: mark; x: Theme.dp(18); width: Theme.dp(26); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.hit ? "✓" : "✕"; color: row.hit ? "#7fe29a" : Theme.headerMuted; font.pointSize: Theme.section; font.weight: Font.Bold }
                    Label { x: mark.x+mark.width+Theme.dp(6); width: odd.x-x-Theme.dp(8); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.text; elide: Text.ElideRight; color: row.hit ? Theme.snow : Theme.headerMuted; font.pointSize: Theme.body; font.weight: row.hit ? Font.DemiBold : Font.Normal }
                    Big { id: odd; x: parent.width-width-Theme.dp(12); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.value; color: row.hit ? Theme.signal : Theme.headerMuted; font.pointSize: Theme.section }
                }
            }
            Component {
                id: duel
                Item {
                    readonly property int chance: row.value===undefined ? 50 : Number(row.value)
                    Accessible.role: Accessible.Row; Accessible.name: row.name+" – "+row.otherName+(row.value===undefined ? "" : ", "+chance+"% : "+(100-chance)+"%")
                    Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } color: Qt.rgba(1,1,1,.055) }
                    readonly property real middle: width/2
                    readonly property real share: Theme.dp(82)
                    Label { x: Theme.dp(8); width: Theme.dp(26); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.number; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                    Image { x: Theme.dp(36); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(24); height: Theme.dp(16); source: row.flag || ""; sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                    LeaderBib { x: parent.middle-parent.share-width; shade: row.bib || "" }
                    BroadcastName { x: Theme.dp(68); width: Math.max(0,parent.middle-parent.share-x-(row.bib ? Theme.dp(22) : 0)); height: parent.height; verticalAlignment: Text.AlignVCenter; full: row.name; font.pointSize: Theme.body*.95 }
                    // Both chances beside one bar; the better one is bright.
                    Item {
                        visible: row.value!==undefined; x: parent.middle-parent.share+Theme.dp(4); width: 2*parent.share-Theme.dp(8); height: parent.height
                        Label { width: Theme.dp(38); height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: chance+"%"; color: chance>=50 ? Theme.signal : Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; font.weight: Font.Bold }
                        Rectangle { x: Theme.dp(44); width: parent.width-Theme.dp(88); height: Theme.dp(7); anchors.verticalCenter: parent.verticalCenter; color: Qt.rgba(1,1,1,.2)
                            Rectangle { width: Math.round(parent.width*chance/100); height: parent.height; color: chance>=50 ? Theme.signal : "#8fa3b8" }
                            Rectangle { visible: chance<50; x: Math.round(parent.width*chance/100); width: parent.width-x; height: parent.height; color: Theme.signal } }
                        Label { x: parent.width-width; width: Theme.dp(38); height: parent.height; verticalAlignment: Text.AlignVCenter; text: (100-chance)+"%"; color: chance<50 ? Theme.signal : Theme.headerMuted; font.family: Theme.bodyFamily; font.pointSize: Theme.caption; font.weight: Font.Bold }
                    }
                    LeaderBib { x: parent.middle+parent.share; shade: row.otherBib || "" }
                    BroadcastName { x: parent.middle+parent.share+(row.otherBib ? Theme.dp(22) : 0); width: Math.max(0,parent.width-Theme.dp(68)-x); height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; full: row.otherName; font.pointSize: Theme.body*.95 }
                    Image { x: parent.width-Theme.dp(60); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(24); height: Theme.dp(16); source: row.otherFlag || ""; sourceSize.width: 72; sourceSize.height: 48; fillMode: Image.PreserveAspectFit }
                    Label { x: parent.width-width-Theme.dp(8); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.otherNumber; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
                }
            }
            Component {
                id: squad
                Item {
                    Accessible.role: Accessible.Row; Accessible.name: row.name+": "+(row.squad || []).join(", ")
                    Rectangle { anchors { fill: parent; topMargin: Theme.dp(2); bottomMargin: Theme.dp(2) } color: Qt.rgba(1,1,1,.06) }
                    Label { x: Theme.dp(6); width: Theme.dp(30); height: parent.height; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter; text: row.lead; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
                    Image { x: Theme.dp(48); anchors.verticalCenter: parent.verticalCenter; width: Theme.dp(48); height: Theme.dp(32); source: row.flag || ""; sourceSize.width: 144; sourceSize.height: 96; fillMode: Image.PreserveAspectFit }
                    Label { id: nation; x: Theme.dp(108); width: Math.min(Theme.dp(168),parent.width*.3); height: parent.height; verticalAlignment: Text.AlignVCenter; text: row.name; color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight; fontSizeMode: Text.HorizontalFit; minimumPointSize: Theme.caption; elide: Text.ElideRight }
                    Grid {
                        columns: Math.max(1,Math.ceil((row.squad || []).length/2))
                        x: nation.x+nation.width+Theme.dp(12); width: parent.width-x-Theme.dp(10)
                        anchors.verticalCenter: parent.verticalCenter; spacing: Theme.dp(5)
                        Repeater {
                            model: row.squad || []
                            Row {
                                width: (parent.width+parent.spacing)/parent.columns-parent.spacing
                                spacing: Theme.dp(4)
                                Label { text: modelData; color: Theme.snow; font.pointSize: Theme.body*.95; fontSizeMode: Text.HorizontalFit; minimumPointSize: 5; width: Math.max(0,parent.width-memberBib.width-Theme.dp(4)) }
                                LeaderBib { id: memberBib; shade: (row.bibs || [])[index] || "" }
                            }
                        }
                    }
                }
            }
        }
    }

    Pane {
        visible: show.active && !show.sample && show.index>=0
        anchors { right: parent.right; top: parent.top }
        padding: 0
        background: Rectangle {
            radius: Theme.controlRadius
            color: Qt.rgba(Theme.stadium.r,Theme.stadium.g,Theme.stadium.b,.85)
        }
        contentItem: Row {
            id: previewTools
            spacing: Theme.dp(4)
            Label {
                objectName: "broadcastPageCounter"
                anchors.verticalCenter: previewTools.verticalCenter
                text: (show.index+1)+" / "+show.slides.length
                Accessible.name: qsTr("Plansza %1 z %2").arg(show.index+1).arg(show.slides.length)
                color: Theme.snow
                font.family: Theme.mono
                font.pointSize: Theme.caption
                leftPadding: Theme.dp(9)
                rightPadding: Theme.dp(5)
            }
            Jump3DButton {
                objectName: "broadcastCustomize"
                text: show.part==="between" ? qsTr("Dostosuj przerwę")
                      : show.part==="ending" ? qsTr("Dostosuj podsumowanie") : qsTr("Dostosuj zapowiedź")
                onClicked: show.customizeRequested()
            }
        }
    }

    // Only a hint which keys there are; it goes away by itself and comes back with the pointer.
    Row {
        id: hint
        objectName: "broadcastHint"
        anchors { right: parent.right; bottom: parent.bottom }
        visible: opacity>0 && !show.sample
        opacity: show.greeting || show.controlsShown || show.held || list.touched || Theme.motion===0 ? .72 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.motion*3 } }
        component Key: Label {
            property string does
            signal used()
            color: Theme.snow; style: Text.Outline; styleColor: Qt.rgba(0,0,0,.55); font.pointSize: Theme.caption; leftPadding: Theme.dp(7); rightPadding: Theme.dp(7); topPadding: Theme.dp(5); bottomPadding: Theme.dp(5)
            Accessible.role: Accessible.Button; Accessible.name: does
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.used() }
        }
        Key { visible: show.held || list.touched; text: qsTr("Pauza"); does: qsTr("Wznów (spacja)"); onUsed: {list.touched=false;show.held=false} }
        Key { text: "←"; does: qsTr("Poprzednia plansza"); onUsed: show.back() }
        Key { text: "→"; does: qsTr("Następna plansza"); onUsed: show.next() }
        Key { text: qsTr("Enter – pomiń"); does: qsTr("Pomiń"); onUsed: show.end(true) }
    }
}
