import QtQuick 2.15
import QtQuick.Controls 2.15
import SjSim 1.0

// What a fan on the stands can do. Every button also has a key, so the hands stay on the picture.
Item {
    id: pad
    objectName: "jump3DFanPad"
    property var scene
    readonly property bool active: scene.role===Jump3DView.Fan && !scene.celebrating
    // True when the key belongs to the fan.
    function key(event,pressed) {
        if(!active || event.modifiers & (Qt.ControlModifier | Qt.AltModifier))return false
        if(scene.flyKey(event.key,pressed,event.modifiers & Qt.ShiftModifier)){if(pressed)scene.seated=false;return true}
        const i=[Qt.Key_1,Qt.Key_2,Qt.Key_3,Qt.Key_4,Qt.Key_T,Qt.Key_5].indexOf(event.key)
        if(i<0)return event.key>=Qt.Key_0 && event.key<=Qt.Key_9 // no other camera while one is a fan
        if(!event.isAutoRepeat)use(i,pressed)
        return true
    }
    function use(what,on) {
        if(what===0)scene.fanUse(Jump3DView.Horn,on)
        else if(what===3)scene.fanHop(on)
        else if(!on)return
        else if(what===5)scene.seated=!scene.seated
        else if(what===4)scene.fanStand(1)
        else scene.fanUse(what===1 ? Jump3DView.Drum : Jump3DView.Shout)
    }
    // The names say where a stand is for somebody who looks at the hill from the outrun.
    readonly property var stands: scene.fanStands.map(function(stand){return {
        name: [qsTr("Lewa"),qsTr("Środkowa"),qsTr("Prawa"),qsTr("Lewa przy zeskoku"),qsTr("Prawa przy zeskoku")][stand.side]+(stand.of>1 ? " "+stand.number : ""),
        note: [qsTr("Po lewej stronie wybiegu, patrząc na skocznię"),qsTr("Za końcem wybiegu, na wprost skoczni"),qsTr("Po prawej stronie wybiegu, patrząc na skocznię"),
               qsTr("Przy płocie po lewej stronie zeskoku, blisko lądujących"),qsTr("Przy płocie po prawej stronie zeskoku, blisko lądujących")][stand.side]}})
    implicitWidth: column.implicitWidth+Theme.dp(20); implicitHeight: column.implicitHeight+Theme.dp(20)
    Accessible.role: Accessible.Grouping; Accessible.name: qsTr("Kibic na trybunie")
    Jump3DGlass { anchors.fill: parent }
    MouseArea { anchors.fill: parent }
    component Act: Jump3DButton {
        property int what
        property string shortcut
        width: Theme.dp(168); leftPadding: Theme.dp(10); rightPadding: Theme.dp(10)
        onPressedChanged: pad.use(what,pressed)
        contentItem: Item {
            implicitWidth: label.implicitWidth+hintKey.implicitWidth+Theme.dp(16); implicitHeight: label.implicitHeight
            Text { id: label; anchors.verticalCenter: parent.verticalCenter; text: parent.parent.text; color: parent.parent.foreground; font: parent.parent.font }
            Text { id: hintKey; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: parent.parent.shortcut; color: Theme.headerMuted; font.family: Theme.mono; font.pointSize: Theme.caption }
        }
    }
    Column {
        id: column
        anchors.centerIn: parent; spacing: Theme.dp(6)
        Act { objectName: "jump3DFanHorn"; what: 0; shortcut: "1"; text: qsTr("Trąbka"); hint: qsTr("Trąbisz, dopóki trzymasz") }
        Act { objectName: "jump3DFanDrum"; what: 1; shortcut: "2"; text: qsTr("Bęben"); hint: qsTr("Jedno uderzenie") }
        Act { objectName: "jump3DFanShout"; what: 2; shortcut: "3"; text: qsTr("Krzyk"); hint: qsTr("Krzyczysz, a ludzie obok razem z tobą") }
        Act { objectName: "jump3DFanHop"; what: 3; shortcut: "4"; text: qsTr("Podskoki"); hint: qsTr("Skaczesz, dopóki trzymasz") }
        Rectangle { width: parent.width; height: 1; color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,.16) }
        CheckBox {
            objectName: "jump3DFanFollow"
            width: Theme.dp(168)
            text: qsTr("Śledź skoczka")
            checked: scene.fanFollow
            palette.windowText: Theme.snow
            font.pointSize: Theme.body
            onClicked: scene.fanFollow=checked
        }
        Act { objectName: "jump3DFanSeat"; what: 5; shortcut: "5"; text: scene.seated ? qsTr("Wstań") : qsTr("Usiądź") }
        Act { objectName: "jump3DFanStand"; what: 4; shortcut: "T"; plain: true; visible: pad.stands.length>1; text: qsTr("Następna trybuna"); hint: qsTr("Każdą trybunę wybierzesz też z listy u góry ekranu") }
        Label { width: Theme.dp(168); wrapMode: Text.WordWrap; text: qsTr("W, S, A, D: chodzenie. Przeciągnij myszą, żeby się rozejrzeć."); color: Theme.headerMuted; font.pointSize: Theme.caption-1 }
    }
}
