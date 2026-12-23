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
                            toggled: index===(timeline.value<.38 ? 0 : timeline.value<.47 ? 1 : timeline.value<.83 ? 2 : 3)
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
                            Rectangle { width: timeline.visualPosition*parent.width; height: parent.height; radius: parent.radius; color: Theme.signal }
                        }
                        handle: Rectangle {
                            width: Theme.dp(14); height: width; radius: width/2; color: Theme.snow
                            x: timeline.leftPadding+timeline.visualPosition*(timeline.availableWidth-width); y: (timeline.height-height)/2
                        }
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
                    Caption { text: qsTr("Kamera") }
                    RowLayout {
                        Layout.fillWidth: true
                        Repeater {
                            model: [qsTr("Rozbieg"),qsTr("Lot"),qsTr("Cały skok")]
                            SButton {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true; dense: true
                                text: modelData
                                primary: studio.single ? index===2 : index===(studio.scene.inrunOnAir ? 0 : 1)
                                onClicked: {
                                    play.stop()
                                    studio.scene.wholeCamera=index===2 ? Math.max(1,studio.scene.wholeCamera) : 0
                                    if(index===0 && studio.scene.inrunCamera===Jump3DView.InrunSame)studio.scene.inrunCamera=Jump3DView.InrunGate
                                    if(index!==2)studio.seek(index===0 ? .2 : .63)
                                }
                            }
                        }
                    }
                    SChoice {
                        Layout.fillWidth: true
                        model: (studio.single ? studio.whole : studio.scene.inrunOnAir ? studio.inrun : studio.flight).map(function(c){return c.name})
                        currentIndex: studio.single ? studio.scene.wholeCamera : studio.scene.inrunOnAir ? studio.order.indexOf(studio.scene.inrunCamera) : studio.scene.camera
                        onActivated: function(index) {
                            if(studio.single)studio.scene.wholeCamera=index
                            else if(studio.scene.inrunOnAir)studio.scene.inrunCamera=studio.order[index]
                            else studio.scene.camera=index
                        }
                    }
                    RowLayout {
                        visible: studio.scene.mirrorable
                        Caption { text: qsTr("Strona") }
                        SButton { text: qsTr("Lewo"); dense: true; primary: studio.scene.mirrored!==studio.leftByDefault; onClicked: studio.scene.mirrored=!studio.leftByDefault }
                        SButton { text: qsTr("Prawo"); dense: true; primary: studio.scene.mirrored===studio.leftByDefault; onClicked: studio.scene.mirrored=studio.leftByDefault }
                    }
                    Caption { id: zoomTitle; visible: !studio.single && !studio.scene.inrunOnAir && studio.scene.camera!==Jump3DView.FirstPerson; text: qsTr("Zoom w locie") }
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
