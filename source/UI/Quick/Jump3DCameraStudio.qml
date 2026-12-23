import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15
import SjSim 1.0

Item {
    id: studio
    objectName: "jump3DCameraStudio"
    visible: false
    property Jump3DView scene
    property var inrun
    property var order
    property var flight
    property var whole
    property var zooms
    property bool leftByDefault
    property bool guides: true
    property bool wasFlying: false
    property string message
    readonly property real panelWidth: Math.min(width*.48,Theme.dp(328))
    readonly property bool turn: scene.freedom===Jump3DView.Turns
    readonly property bool travel: scene.freedom===Jump3DView.Travels
    readonly property bool single: scene.wholeCamera!==Jump3DView.WholeNone
    readonly property var cuts: scene.studioCuts
    readonly property int part: Number(cuts.part)
    readonly property bool edge: part===1
    readonly property bool touch: part===3
    readonly property bool split: cuts.edge>=0
    readonly property bool separateLanding: cuts.landing>=0
    property bool tuning: false
    function selectPart(index) {
        play.stop()
        scene.wholeCamera=0
        if(index===0 && scene.inrunCamera===Jump3DView.InrunSame)scene.inrunCamera=Jump3DView.InrunGate
        if(index===1 && !split)scene.setStudioCut("edge",1)
        if(index===3 && !separateLanding)scene.setStudioCut("landing",1)
        const times=[(split ? cuts.entry : .4)*.5,.4,
                     (cuts.exit+(separateLanding ? cuts.final : .85))*.5,.85]
        seek(index===1 && cuts.after===0 ? .3999 : times[index])
    }
    function positionFor(key) {
        return key==="before" ? cuts.entry : key==="after" ? cuts.exit : cuts.final
    }
    function atCursor(key) {
        if(key==="before")return (.4-timeline.value)*cuts.runSeconds/.4
        return (key==="after" ? timeline.value-.4 : .85-timeline.value)*cuts.flightSeconds/.45
    }
    component Cut: ColumnLayout {
        id: cut
        property string key
        property string title
        property real maximum
        readonly property real minimum: key==="before" ? .05 : 0
        readonly property real here: studio.atCursor(key)
        Layout.fillWidth: true
        spacing: 0
        function moveTo(value) {
            play.stop()
            studio.scene.setStudioCut(key,Math.max(minimum,Math.min(maximum,Math.round(value*100)/100)))
            studio.seek(Math.min(1,studio.positionFor(key)+.0001))
        }
        Caption { text: cut.title }
        RowLayout {
            Layout.fillWidth: true
            SButton { text: "−"; dense: true; autoRepeat: true; Accessible.name: cut.title+" −0,01 s"; onClicked: cut.moveTo(studio.cuts[cut.key]-.01) }
            Label { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; color: Theme.ink; font.family: Theme.mono; font.pointSize: Theme.body; text: Number(studio.cuts[cut.key]).toLocaleString(Qt.locale(Theme.localeName),"f",2)+" s" }
            SButton { text: "+"; dense: true; autoRepeat: true; Accessible.name: cut.title+" +0,01 s"; onClicked: cut.moveTo(studio.cuts[cut.key]+.01) }
            SButton {
                text: qsTr("Tutaj"); dense: true
                hint: qsTr("Przenieś zmianę kamery do wskazanego miejsca na osi")
                enabled: cut.here>=cut.minimum && cut.here<=cut.maximum
                onClicked: cut.moveTo(cut.here)
            }
        }
        Jump3DSlider {
            Layout.fillWidth: true; minimum: cut.minimum; maximum: Math.max(minimum,cut.maximum); step: .01
            value: studio.cuts[cut.key]; showValue: false
            onCommitted: function(value){cut.moveTo(value)}
        }
    }
    signal editingStarted()
    signal saved()
    function openEditor() {
        if(!scene.beginStudio())return
        wasFlying=scene.flying
        scene.flying=false
        visible=true
        editingStarted()
        message=""
        seek(scene.inrunOnAir ? .2 : .63)
        scroller.contentY=0
        scene.forceActiveFocus()
    }
    function finish(apply) {
        play.stop()
        scene.endStudio(apply)
        scene.flying=wasFlying
        visible=false
        scene.forceActiveFocus()
        if(apply)saved()
    }
    function seek(value) {
        timeline.value=value
        scene.studioSeek(value)
    }
    function togglePlay() {
        if(play.running)play.stop()
        else {if(timeline.value>=1)seek(0);play.start()}
    }
    function file(save) {
        play.stop()
        message=scene.studioFile(save)
        scene.forceActiveFocus()
    }
    Timer {
        id: play
        interval: 32; repeat: true
        onTriggered: {studio.seek(Math.min(1,timeline.value+.004));if(timeline.value>=1)stop()}
    }
    Item {
        id: screen
        anchors { left: parent.left; right: panel.left; top: parent.top; bottom: parent.bottom }
        Repeater {
            model: studio.guides ? 4 : 0
            Rectangle {
                required property int index
                width: index<2 ? 1 : screen.width
                height: index<2 ? screen.height : 1
                x: index<2 ? Math.round(screen.width*(index+1)/3) : 0
                y: index<2 ? 0 : Math.round(screen.height*(index-1)/3)
                color: "#68ffffff"
            }
        }
        Jump3DGlass {
            anchors { top: parent.top; left: parent.left; margins: Theme.dp(12) }
            width: tools.width+Theme.dp(8); height: tools.height+Theme.dp(8)
            Row {
                id: tools
                anchors.centerIn: parent; spacing: Theme.dp(4)
                Jump3DButton { text: qsTr("Siatka"); checked: studio.guides; onClicked: studio.guides=!studio.guides }
                Jump3DButton {
                    text: pressed ? qsTr("Poprzedni kadr") : qsTr("Porównaj")
                    hint: qsTr("Przytrzymaj, aby zobaczyć poprzedni kadr")
                    onPressedChanged: studio.scene.compareStudio(pressed)
                }
            }
        }
        Jump3DGlass {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Theme.dp(14) }
            width: Math.min(parent.width-Theme.dp(20),Theme.dp(640)); height: strip.height+Theme.dp(18)
            Column {
                id: strip
                width: parent.width-Theme.dp(20); anchors.centerIn: parent
                Row {
                    width: parent.width
                    Repeater {
                        model: [qsTr("Rozbieg"),qsTr("Próg"),qsTr("Lot"),qsTr("Lądowanie")]
                        Jump3DButton {
                            required property int index
                            required property string modelData
                            plain: true
                            width: strip.width/4
                            text: modelData; font.pointSize: Theme.caption
                            toggled: index===(studio.single ? (timeline.value<.38 ? 0 : timeline.value<.47 ? 1 : timeline.value<.83 ? 2 : 3) : studio.part)
                            onClicked: {play.stop();studio.seek([.2,.4,.63,.85][index])}
                        }
                    }
                }
                RowLayout {
                    width: parent.width
                    Jump3DButton {
                        text: play.running ? "Ⅱ" : "▶"; hint: qsTr("Odtwórz lub zatrzymaj próbny skok")
                        Accessible.name: hint; onClicked: studio.togglePlay()
                    }
                    Slider {
                        id: timeline
                        objectName: "jump3DCameraTimeline"
                        Accessible.name: qsTr("Próbny skok")
                        Layout.fillWidth: true
                        onPressedChanged: if(pressed)play.stop()
                        onMoved: studio.scene.studioSeek(value)
                        background: Rectangle {
                            x: timeline.leftPadding; y: timeline.height/2-height/2
                            width: timeline.availableWidth; height: Theme.dp(4); radius: height/2
                            color: "#60ffffff"
                            Repeater {
                                model: !studio.visible || studio.single || studio.cuts.entry===undefined ? [] : [studio.split ? studio.cuts.entry : -1,
                                    studio.split || studio.scene.inrunCamera!==Jump3DView.InrunSame ? studio.cuts.exit : -1,
                                    studio.separateLanding ? studio.cuts.final : -1]
                                Rectangle {
                                    required property real modelData
                                    visible: modelData>=0
                                    x: modelData*(parent.width-timeline.handle.width)+timeline.handle.width/2-width/2
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.dp(2); height: Theme.dp(16); color: Theme.snow; z: 1
                                }
                            }
                            Rectangle { width: timeline.visualPosition*parent.width; height: parent.height; radius: parent.radius; color: Theme.signal }
                        }
                        handle: Rectangle {
                            width: Theme.dp(14); height: width; radius: width/2; color: Theme.snow
                            x: timeline.leftPadding+timeline.visualPosition*(timeline.availableWidth-width); y: (timeline.height-height)/2
                        }
                    }
                    Label {
                        visible: studio.tuning && !studio.single
                        Layout.preferredWidth: Theme.dp(74)
                        horizontalAlignment: Text.AlignRight
                        font.family: Theme.mono; font.pointSize: Theme.caption
                        color: Theme.snow
                        readonly property real offset: timeline.value<.4 ? -studio.atCursor("before") : timeline.value<=.85 ? studio.atCursor("after") : 0
                        text: timeline.value>.85 ? "—" : (offset>0 ? "+" : "")+Number(offset).toLocaleString(Qt.locale(Theme.localeName),"f",2)+" s"
                        Accessible.name: qsTr("Czas od wybicia")+ " " + text
                    }
                }
            }
        }
    }
    component Caption: Label {
        color: Theme.muted; font.pointSize: Theme.caption
        Layout.fillWidth: true; wrapMode: Text.WordWrap
    }
    component Adjust: Jump3DSlider {
        property string key
        Layout.fillWidth: true
        value: studio.scene.studioValues[key] || 0
        onCommitted: function(value){studio.scene.studioAdjust(key,value)}
        decimals: 1; step: .1
    }
    Rectangle {
        id: panel
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: studio.panelWidth; color: Theme.surface
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: function(wheel){wheel.accepted=true} }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: Theme.dp(14); spacing: Theme.dp(8)
            Label { text: qsTr("Edytor kamer"); font.family: Theme.displayFamily; font.pointSize: Theme.title; color: Theme.ink }
            Caption { text: studio.scene.studioValues.hill || qsTr("Próbny skok") }
            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }
            Flickable {
                id: scroller
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; contentHeight: controls.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                ColumnLayout {
                    id: controls
                    width: scroller.width-Theme.dp(10); spacing: Theme.dp(7)
                    RowLayout {
                        Layout.fillWidth: true
                        Caption { text: qsTr("Ujęcia") }
                        SButton {
                            text: qsTr("Jedna kamera"); dense: true; primary: studio.single
                            onClicked: {play.stop();studio.scene.wholeCamera=studio.single ? 0 : 1}
                        }
                    }
                    GridLayout {
                        visible: !studio.single
                        Layout.fillWidth: true; columns: 2
                        Repeater {
                            model: [qsTr("Rozbieg"),qsTr("Próg"),qsTr("Lot"),qsTr("Lądowanie")]
                            SButton {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true; Layout.preferredWidth: 1; dense: true
                                readonly property bool extra: (index===1 && !studio.split) || (index===3 && !studio.separateLanding)
                                text: (extra ? "+ " : "")+modelData
                                primary: studio.part===index
                                hint: extra ? qsTr("Dodaj osobną kamerę") : ""
                                onClicked: studio.selectPart(index)
                            }
                        }
                    }
                    SChoice {
                        Layout.fillWidth: true
                        model: studio.single ? studio.whole.map(function(c){return c.name}) :
                            studio.edge ? [qsTr("Przy krawędzi"),qsTr("Z boku progu"),qsTr("Najazd na szynie")] :
                            studio.touch ? studio.flight.slice(0,4).map(function(c){return c.name}) :
                            (studio.scene.inrunOnAir ? studio.inrun : studio.flight).map(function(c){return c.name})
                        currentIndex: studio.single ? studio.scene.wholeCamera : studio.edge ? studio.cuts.edge :
                            studio.touch ? studio.cuts.landing : studio.scene.inrunOnAir ? studio.order.indexOf(studio.scene.inrunCamera) : studio.scene.camera
                        onActivated: function(index) {
                            play.stop()
                            if(studio.single)studio.scene.wholeCamera=index
                            else if(studio.edge)studio.scene.setStudioCut("edge",index)
                            else if(studio.touch)studio.scene.setStudioCut("landing",index)
                            else if(studio.scene.inrunOnAir)studio.scene.inrunCamera=studio.order[index]
                            else studio.scene.camera=index
                        }
                    }
                    SButton {
                        visible: studio.edge || studio.touch
                        Layout.fillWidth: true; dense: true; quiet: true
                        text: studio.edge ? qsTr("Połącz z rozbiegiem") : qsTr("Połącz z lotem")
                        onClicked: {play.stop();studio.scene.setStudioCut(studio.edge ? "edge" : "landing",-1)}
                    }
                    SButton {
                        visible: !studio.single && (studio.split || studio.separateLanding || studio.scene.inrunCamera!==Jump3DView.InrunSame)
                        Layout.fillWidth: true; dense: true
                        text: qsTr("Moment zmiany kamery")+(studio.tuning ? "  ▴" : "  ▾")
                        onClicked: {play.stop();studio.tuning=!studio.tuning}
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; visible: studio.tuning && !studio.single
                        Cut { visible: studio.split; key: "before"; title: qsTr("Próg · przed wybiciem"); maximum: Math.min(3,studio.cuts.runSeconds || 3) }
                        Cut { visible: studio.split || studio.scene.inrunCamera!==Jump3DView.InrunSame; key: "after"; title: qsTr("Lot · po wybiciu"); maximum: Math.min(1.5,.65*(studio.cuts.flightSeconds || 4)) }
                        Cut { visible: studio.separateLanding; key: "touch"; title: qsTr("Lądowanie · przed kontaktem"); maximum: Math.min(2,(studio.cuts.flightSeconds || 4)-studio.cuts.after-.1) }
                    }
                    RowLayout {
                        visible: studio.scene.mirrorable
                        Caption { text: qsTr("Strona") }
                        SButton { text: qsTr("Lewo"); dense: true; primary: studio.scene.mirrored!==studio.leftByDefault; onClicked: studio.scene.mirrored=!studio.leftByDefault }
                        SButton { text: qsTr("Prawo"); dense: true; primary: studio.scene.mirrored===studio.leftByDefault; onClicked: studio.scene.mirrored=studio.leftByDefault }
                    }
                    Caption { id: zoomTitle; visible: studio.part===2 && studio.scene.camera!==Jump3DView.FirstPerson; text: qsTr("Zoom w locie") }
                    SChoice {
                        visible: zoomTitle.visible
                        Layout.fillWidth: true; model: studio.zooms.map(function(c){return c.name})
                        currentIndex: studio.scene.flightZoom
                        onActivated: function(index){studio.scene.flightZoom=index}
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }
                    Adjust { key: "zoom"; caption: qsTr("Powiększenie"); minimum: 1/3; maximum: 10/3; step: .01; decimals: 2; unit: "×" }
                    Adjust { key: "pan"; caption: qsTr("Obrót"); minimum: studio.turn ? -126 : -180; maximum: -minimum; unit: "°"; step: 1; decimals: 0 }
                    Adjust { key: "angle"; caption: qsTr("Nachylenie"); minimum: studio.turn ? -44 : studio.travel ? -20 : -60; maximum: studio.turn ? 44 : studio.travel ? 85 : 90; unit: "°"; step: 1; decimals: 0 }
                    Adjust { visible: studio.scene.station || studio.turn || studio.travel; key: "height"; caption: qsTr("Wysokość"); minimum: studio.turn ? .8 : -12; maximum: studio.travel ? 25 : 60; unit: " m" }
                    Adjust { visible: studio.scene.station || studio.turn || studio.travel; key: "shift"; caption: studio.turn ? qsTr("Wzdłuż skoczni") : qsTr("Przesunięcie"); minimum: studio.turn ? -1.05 : -25; maximum: studio.turn ? 2.2 : 25; step: studio.turn ? .01 : .1; decimals: studio.turn ? 2 : 1; unit: studio.turn ? "" : " m" }
                    Adjust { visible: studio.scene.station || studio.turn; key: "distance"; caption: qsTr("Odsunięcie"); minimum: studio.turn ? -25 : -100; maximum: 206; unit: " m" }
                    SButton { dense: true; quiet: true; text: qsTr("Przywróć domyślny kadr"); onClicked: studio.scene.resetView() }
                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.divider }
                    Caption { text: qsTr("Zestaw kamer · .sjsim-camera") }
                    RowLayout {
                        SButton { Layout.fillWidth: true; dense: true; text: qsTr("Wczytaj"); onClicked: studio.file(false) }
                        SButton { Layout.fillWidth: true; dense: true; text: qsTr("Eksportuj"); hint: qsTr("Zapisz wszystkie kamery do udostępnienia"); onClicked: studio.file(true) }
                    }
                }
            }
            Caption { visible: text.length>0; text: studio.message }
            RowLayout {
                Layout.fillWidth: true
                SButton { dense: true; text: qsTr("Anuluj"); onClicked: studio.finish(false) }
                SButton { objectName: "jump3DStudioApply"; Layout.fillWidth: true; primary: true; text: qsTr("Zapisz dla skoczni"); onClicked: studio.finish(true) }
            }
        }
    }
}
