import QtQuick 2.15
import QtQuick.Controls 2.15

// The viewer is one of the five judges: one click gives the style mark, or digits and Enter.
Item {
    id: desk
    objectName: "jump3DJudgeDesk"
    property bool waiting: false     // the result waits for this mark
    property int seat: 0             // 0..4
    property var summary: ({})       // of the jump
    property bool fallen: false
    readonly property var letters: ["A","B","C","D","E"]
    property bool lower: false       // marks under 15, seldom needed
    property real chosen: 0          // with the keys, before Enter
    property string typed: ""
    property real accepted: 0
    readonly property var marks: {const list=[];for(let m=lower ? 1 : 15;m<=(lower ? 14.5 : 20);m+=.5)list.push(m);return list}
    function text(mark) {return Number(mark).toLocaleString(Qt.locale(Theme.localeName),'f',1)}
    function give(mark) {if(waiting && mark>=1 && mark<=20 && ui.giveStyleMark(mark)){accepted=mark;typed="";thanks.restart()}}
    // True when the key belongs to the desk.
    function key(event) {
        if(!waiting || event.modifiers & (Qt.ControlModifier | Qt.AltModifier))return false
        const digit=event.key>=Qt.Key_0 && event.key<=Qt.Key_9 ? String(event.key-Qt.Key_0) : event.key===Qt.Key_Comma || event.key===Qt.Key_Period ? "," : ""
        if(digit.length) {
            const next=typed+digit
            if(/^([1-9]|1[0-9]|20)?$|^([1-9]|1[0-9]),[05]?$|^20,0?$/.test(next)){typed=next;const value=parseFloat(next.replace(",","."));if(value>=1){chosen=value;lower=value<15 && !(value<3 && next.indexOf(",")<0)}}
            return true
        }
        if(event.key===Qt.Key_Backspace){typed=typed.slice(0,-1);chosen=typed.length ? parseFloat(typed.replace(",",".")) : 0;return true}
        if(event.key===Qt.Key_Left || event.key===Qt.Key_Right){typed="";chosen=Math.max(1,Math.min(20,(chosen>0 ? chosen : 17.5)+(event.key===Qt.Key_Left ? -.5 : .5)));lower=chosen<15;return true}
        if((event.key===Qt.Key_Return || event.key===Qt.Key_Enter || event.key===Qt.Key_Space) && chosen>=1){if(!event.isAutoRepeat)give(chosen);return true}
        return event.key===Qt.Key_Space // the next jump comes after the mark
    }
    onWaitingChanged: if(waiting){typed="";chosen=0;accepted=0;lower=fallen}
    Timer { id: thanks; interval: 1600 }
    readonly property bool shown: waiting || thanks.running
    property real progress: shown ? 1 : 0
    Behavior on progress { NumberAnimation { duration: Theme.motion*2; easing.type: Easing.OutCubic } }
    opacity: progress; visible: progress>0; enabled: waiting
    implicitWidth: column.implicitWidth+Theme.dp(28); implicitHeight: column.implicitHeight+Theme.dp(24)
    transform: Translate { y: Theme.dp(16)*(1-desk.progress) }
    Accessible.role: Accessible.Grouping; Accessible.name: title.text
    Jump3DGlass { anchors.fill: parent; color: Qt.rgba(Theme.stadium.r*.55,Theme.stadium.g*.55,Theme.stadium.b*.55,.94) }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel.accepted=true }
    Column {
        id: column
        anchors.centerIn: parent; spacing: Theme.dp(10)
        Row {
            spacing: Theme.dp(18)
            Column {
                anchors.verticalCenter: parent.verticalCenter
                Label { id: title; text: desk.waiting ? qsTr("Twoja nota za styl") : qsTr("Nota przyjęta: %1").arg(desk.text(desk.accepted)); color: Theme.snow; font.family: Theme.displayFamily; font.pointSize: Theme.section; font.weight: Theme.displayWeight }
                Label { text: desk.waiting && desk.chosen>0 ? qsTr("Wybrana: %1. Enter zatwierdza.").arg(desk.typed.length ? desk.typed : desk.text(desk.chosen)) : [desk.summary.name,desk.summary.distance].filter(function(part){return !!part}).join(" · "); color: desk.waiting && desk.chosen>0 ? Theme.signal : Theme.headerMuted; font.pointSize: Theme.caption }
            }
            // What the others have already given; the own place is marked.
            Row {
                anchors.verticalCenter: parent.verticalCenter; spacing: Theme.dp(6)
                Repeater {
                    model: desk.summary.judges || []
                    Column {
                        required property var modelData
                        required property int index
                        readonly property bool own: index===desk.seat
                        Accessible.role: Accessible.StaticText
                        Accessible.name: (own ? qsTr("Twoje miejsce") : qsTr("Sędzia %1").arg(desk.letters[index]))+": "+mark.text
                        Label { anchors.horizontalCenter: parent.horizontalCenter; text: parent.own ? qsTr("Ty") : desk.letters[parent.index]; color: parent.own ? Theme.signal : Theme.headerMuted; font.pointSize: Theme.caption-1; font.weight: Font.DemiBold; Accessible.ignored: true }
                        Rectangle {
                            width: Theme.dp(44); height: mark.implicitHeight+Theme.dp(6); radius: Theme.controlRadius/2
                            color: Qt.rgba(Theme.snow.r,Theme.snow.g,Theme.snow.b,parent.own ? 0 : .12); border.width: parent.own ? 1 : 0; border.color: Theme.signal
                            Label { id: mark; anchors.centerIn: parent; text: parent.parent.own && desk.accepted>0 ? desk.text(desk.accepted) : parent.parent.modelData.revealed ? parent.parent.modelData.text : "—"; color: Theme.snow; font.family: Theme.mono; font.pointSize: Theme.body; Accessible.ignored: true }
                        }
                    }
                }
            }
        }
        Grid {
            columns: desk.lower ? 10 : 11; spacing: Theme.dp(4); visible: desk.waiting
            Repeater {
                model: desk.marks
                Jump3DButton {
                    required property real modelData
                    objectName: "jump3DMark"+String(modelData).replace(".","_")
                    implicitWidth: Theme.dp(50); leftPadding: 0; rightPadding: 0
                    text: desk.text(modelData); font.family: Theme.mono
                    checked: desk.chosen===modelData
                    Accessible.name: qsTr("Nota %1").arg(text)
                    onClicked: desk.give(modelData)
                }
            }
        }
        Row {
            spacing: Theme.dp(10); visible: desk.waiting
            Jump3DButton { objectName: "jump3DLowerMarks"; plain: true; text: desk.lower ? qsTr("Noty od 15,0 do 20,0") : qsTr("Niższe noty: od 1,0"); font.pointSize: Theme.caption; onClicked: desk.lower=!desk.lower }
            Label { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Kliknij notę albo wpisz ją i naciśnij Enter. Wynik czeka na ciebie."); color: Theme.headerMuted; font.pointSize: Theme.caption }
        }
    }
}
